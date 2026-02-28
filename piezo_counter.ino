// =============================================================================
// Compteur d'impulsions Piezo — Arduino Uno R3
// =============================================================================
// Brochage :
//   D10  → Signal numérique Piezo Z-Probe  (entrée, PCINT, actif bas)
//   D8   → Bouton start / reset            (INPUT_PULLUP, actif LOW)
//   D9   → LED fin de session              (sortie)
//   A0   → Contraste LCD (LOW=allumé, HIGH=éteint)
//   D7   → Buzzer WT-1205 (transducteur passif, piloté par tone() à 2400 Hz)
//   D12  → LCD RS
//   D11  → LCD EN
//   D5   → LCD D4
//   D4   → LCD D5
//   D3   → LCD D6
//   D2   → LCD D7
// =============================================================================

#include <LiquidCrystal.h>

// ── Broches ──────────────────────────────────────────────────────────────────
#define PIN_PIEZO     10   // PB2 — Pin Change Interrupt (PCINT2 / PCIE0)
#define PIN_CONTRAST  A0   // Sortie numérique contraste LCD (LOW=allumé)
#define PIN_BUZZER     7   // Buzzer passif WT-1205 (tone 2400 Hz)
#define BUZZER_FREQ  440      // fréquence buzzer (Hz)
#define PIN_BUTTON     8   // PB0
#define PIN_LED        9   // PB1

// ── LCD : RS, EN, D4, D5, D6, D7 ────────────────────────────────────────────
LiquidCrystal lcd(12, 11, 5, 4, 3, 2);

// ── Constantes de temporisation ──────────────────────────────────────────────
static const unsigned long SESSION_MS  = 120000UL;  // 2 minutes
static const unsigned long WINDOW_MS   =  10000UL;  // fenêtre taux/10 s
static const unsigned long DEBOUNCE_MS =     50UL;

// ── Machine d'états ──────────────────────────────────────────────────────────
enum State { WAITING, COUNTING, DONE };
State state = WAITING;

// ── Variables partagées ISR / boucle principale ───────────────────────────────
volatile unsigned long totalCount     = 0;
volatile unsigned long windowCount    = 0;
volatile bool          lastPiezoState  = false;
volatile bool          piezoFlag       = false; // front descendant à traiter
volatile bool          risingFlag      = false; // front montant à traiter

// ── Variables de la boucle principale ────────────────────────────────────────
unsigned long displayRate  = 0;
unsigned long sessionStart = 0;
unsigned long windowStart  = 0;

// Score
uint8_t       score        = 0;

// Etat de comptage piezo (machine d'états anti-double-comptage)
enum PiezoState { PIEZO_IDLE, PIEZO_ACTIVE, PIEZO_COOLDOWN };
PiezoState piezoState = PIEZO_IDLE;

// Buzzer
unsigned long beepUntil    = 0;   // timestamp fin du bip dédié (départ / fin)

// Décompte sonore (15 dernières secondes)
unsigned long lastCountdownBeep = 0;   // timestamp du dernier bip de décompte
static const unsigned long SESSION_COUNTDOWN_MS = 15000UL;  // déclenchement décompte
static const unsigned long BEEP_DURATION_MS     =    80UL;  // durée de chaque bip

// Lockout comptage (anti-rebond piezo, géré dans la boucle principale)
unsigned long lastCountTime = 0;
static const unsigned long LOCKOUT_MS = 50UL;  // délai post-front-montant (anti-EMI buzzer)

// Rafraîchissement LCD
unsigned long lastLcdUpdate = 0;
static const unsigned long LCD_MS = 200UL;  // période rafraîchissement LCD

// Bouton
bool          lastButtonReading  = HIGH;
bool          stableButtonState  = HIGH;   // état stable après anti-rebond
bool          buttonPressed      = false;
unsigned long debounceTimer      = 0;

// =============================================================================
// ISR — Pin Change Interrupt sur D10 (PB2 = PCINT2)
// Comptage sur front descendant (signal actif bas).
// =============================================================================
ISR(PCINT0_vect)
{
    bool s = (PINB >> 2) & 0x01;
    if (!s && lastPiezoState) {    // front descendant
        piezoFlag  = true;
    } else if (s && !lastPiezoState) { // front montant
        risingFlag = true;
    }
    lastPiezoState = s;
}

// =============================================================================
// Helpers
// =============================================================================
void clearCounters()
{
    noInterrupts();
    totalCount  = 0;
    windowCount = 0;
    interrupts();
    displayRate = 0;
}

void showWaiting()
{
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print(" Appuyez pour   ");
    lcd.setCursor(0, 1);
    lcd.print(" demarrer...    ");
}

void startSession()
{
    clearCounters();
    // Effacer tout flag piezo accumulé pendant l'attente
    noInterrupts();
    piezoFlag  = false;
    risingFlag = false;
    interrupts();
    piezoState       = PIEZO_IDLE;
    lastCountTime    = millis();
    lastCountdownBeep = 0;
    sessionStart  = millis();
    windowStart   = millis();
    state         = COUNTING;
    digitalWrite(PIN_LED, LOW);
    beepUntil     = millis() + 200UL;  // bip court au départ
    lcd.clear();
}

void goToWaiting()
{
    clearCounters();
    state     = WAITING;
    noInterrupts();
    piezoFlag  = false;
    risingFlag = false;
    interrupts();
    piezoState        = PIEZO_IDLE;
    lastCountdownBeep = 0;
    beepUntil         = 0;
    noTone(PIN_BUZZER);
    digitalWrite(PIN_LED, LOW);
    showWaiting();
}

// =============================================================================
// computeScore()
// =============================================================================
uint8_t computeScore(unsigned long count)
{
    if      (count <= 10) return 25;
    else if (count <= 20) return 50;
    else if (count <= 30) return 75;
    else                  return 100;
}

// =============================================================================
// setup()
// =============================================================================
void setup()
{
    pinMode(PIN_PIEZO,    INPUT_PULLUP);
    pinMode(PIN_BUTTON,   INPUT_PULLUP);
    pinMode(PIN_LED,      OUTPUT);
    digitalWrite(PIN_LED, LOW);

    pinMode(PIN_BUZZER, OUTPUT);
    noTone(PIN_BUZZER);               // buzzer éteint au démarrage

    // Contraste LCD : LOW = allumé, HIGH = éteint
    pinMode(PIN_CONTRAST, OUTPUT);
    digitalWrite(PIN_CONTRAST, LOW);   // allumé au démarrage

    // Pin Change Interrupt sur D10 (PB2 = PCINT2, groupe PCIE0)
    PCICR  |= (1 << PCIE0);
    PCMSK0 |= (1 << PCINT2);

    lcd.begin(16, 2);
    lcd.print("  Initialisation");
    lcd.setCursor(0, 1);
    lcd.print("  en cours...   ");
    delay(800);

    goToWaiting();
}

// =============================================================================
// loop()
// =============================================================================
void loop()
{
    unsigned long now = millis();

    // ── 1. Gestion du bouton (anti-rebond) ────────────────────────────────────
    bool reading = digitalRead(PIN_BUTTON);

    if (reading != lastButtonReading) {
        debounceTimer = now;          // réarmement sur tout changement
    }
    lastButtonReading = reading;

    if ((now - debounceTimer) >= DEBOUNCE_MS) {
        // Signal stable depuis 50 ms — détection du front descendant
        if (reading == LOW && stableButtonState == HIGH) {
            buttonPressed = true;
        }
        stableButtonState = reading;  // mise à jour de l'état stable
    }

    if (buttonPressed) {
        buttonPressed = false;
        switch (state) {
            case WAITING:  startSession(); break;  // lancement
            case COUNTING: goToWaiting();  break;  // annulation / reset
            case DONE:     goToWaiting();  break;  // retour à l'attente
        }
    }

    // ── 2. Traitement flags piezo (machine d'états) ──────────────────────────────
    if (piezoFlag) {
        piezoFlag = false;
        if (state == COUNTING && piezoState == PIEZO_IDLE) {
            // Impulsion valide : on n'accepte que si on était au repos
            noInterrupts();
            totalCount++;
            windowCount++;
            interrupts();
            piezoState = PIEZO_ACTIVE;   // attendre le front montant
        }
    }
    if (risingFlag) {
        risingFlag    = false;
        if (piezoState == PIEZO_ACTIVE) {
            piezoState    = PIEZO_COOLDOWN;  // entrer en cooldown anti-EMI
            lastCountTime = now;             // armer le timer de cooldown
        }
    }
    // Sortie du cooldown après LOCKOUT_MS
    if (piezoState == PIEZO_COOLDOWN && (now - lastCountTime >= LOCKOUT_MS)) {
        piezoState = PIEZO_IDLE;
    }

    // ── 3. Fin de session (timeout 2 min) ─────────────────────────────────────
    if (state == COUNTING && (now - sessionStart >= SESSION_MS)) {
        noInterrupts();
        displayRate = windowCount;
        windowCount = 0;
        interrupts();
        score     = computeScore(totalCount);
        state     = DONE;
        beepUntil = millis() + 3000UL;  // bip long de fin (3 s)
        digitalWrite(PIN_LED, HIGH);
    }

    // ── 4. Rafraîchissement fenêtre 10 s ──────────────────────────────────────
    if (state == COUNTING && (now - windowStart >= WINDOW_MS)) {
        noInterrupts();
        displayRate = windowCount;
        windowCount = 0;
        interrupts();
        windowStart = now;
    }

    // ── 5. Affichage LCD (non-bloquant, toutes les 200 ms) ───────────────────
    if (state == WAITING) return;   // message statique, rien à rafraîchir

    if (now - lastLcdUpdate < LCD_MS) {
        // Pas encore l'heure de rafraîchir — on gère quand même le buzzer
        if (now < beepUntil) {
            tone(PIN_BUZZER, BUZZER_FREQ);
        } else if (state == COUNTING && !digitalRead(PIN_PIEZO)) {
            tone(PIN_BUZZER, BUZZER_FREQ);
        } else {
            noTone(PIN_BUZZER);
        }
        return;
    }
    lastLcdUpdate = now;

    // Lecture atomique du total
    noInterrupts();
    unsigned long total = totalCount;
    interrupts();

    // Temps écoulé (plafonné à 120 s)
    unsigned long elapsedSec = (now - sessionStart) / 1000UL;
    if (elapsedSec > 120) elapsedSec = 120;
    unsigned int mm = (unsigned int)(elapsedSec / 60);
    unsigned int ss = (unsigned int)(elapsedSec % 60);

    char buf[17];

    // Ligne 1 : "I:XXXXX  /10:XXX"
    snprintf(buf, sizeof(buf), "I:%-5lu  /10:%-3lu", total, displayRate);
    lcd.setCursor(0, 0);
    lcd.print(buf);

    // Ligne 2 : chronomètre ou fin
    lcd.setCursor(0, 1);
    if (state == DONE) {
        char scoreBuf[17];
        snprintf(scoreBuf, sizeof(scoreBuf), "Score :  %3u/100", score);
        lcd.print(scoreBuf);
    } else {
        snprintf(buf, sizeof(buf), "Temps :  %02u:%02u  ", mm, ss);
        lcd.print(buf);
    }

    // ── 6. Décompte sonore (15 dernières secondes) ──────────────────────────────
    if (state == COUNTING) {
        unsigned long remaining = SESSION_MS - (now - sessionStart);
        unsigned long beepInterval = 0;

        if      (remaining <= 5000UL)  beepInterval =  250UL;  // < 5 s  : bip rapide
        else if (remaining <= 10000UL) beepInterval =  500UL;  // < 10 s : bip moyen
        else if (remaining <= SESSION_COUNTDOWN_MS) beepInterval = 1000UL; // < 15 s : bip lent

        if (beepInterval > 0 && (now - lastCountdownBeep >= beepInterval)) {
            beepUntil         = now + BEEP_DURATION_MS;  // bip court de 80 ms
            lastCountdownBeep = now;
        }
    }

    // ── 7. Gestion buzzer (priorité : bip dédié > piezo actif > silence) ─────
    if (now < beepUntil) {
        tone(PIN_BUZZER, BUZZER_FREQ);                   // bip dédié (départ ou fin)
    } else if (state == COUNTING && !digitalRead(PIN_PIEZO)) {
        tone(PIN_BUZZER, BUZZER_FREQ);                   // impulsion piezo active
    } else {
        noTone(PIN_BUZZER);
    }
}
