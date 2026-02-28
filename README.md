# Compteur d'impulsions Piezo — Arduino Uno R3

Projet de comptage d'impulsions sur signal numérique issu d'un capteur piezo Z-Probe, avec affichage LCD, buzzer sonore, score de session, remise à zéro par bouton et arrêt automatique au bout de 2 minutes.

---

## Matériel requis

| Composant | Référence / Description |
|---|---|
| Microcontrôleur | Arduino Uno R3 |
| Afficheur | LCD 1602 (2 lignes × 16 colonnes), interface parallèle 4 bits |
| Capteur | Piezo Z-Probe — sortie signal numérique, actif bas, pull-up interne |
| Bouton | Bouton poussoir (pull-up interne, actif bas) |
| LED | LED indicatrice (couleur au choix) + résistance de limitation |
| Buzzer | WT-1205 (transducteur magnétique passif, 440 Hz) + transistor NPN BC547 + résistance base 1 kΩ |

---

## Brochage

| Signal | Broche Arduino |
|---|---|
| Piezo Z-Probe (signal numérique, actif bas) | `D10` (INPUT_PULLUP) |
| Buzzer WT-1205 | `D7` |
| Contraste LCD (V0) | `A0` (sortie numérique) |
| Bouton poussoir | `D8` (INPUT_PULLUP) |
| LED fin de session | `D9` |
| LCD RS | `D12` |
| LCD EN | `D11` |
| LCD D4 | `D5` |
| LCD D5 | `D4` |
| LCD D6 | `D3` |
| LCD D7 | `D2` |
| LCD VCC / GND | 5 V / GND |

> **ℹ️ Note sur D10 :** Configurée en `INPUT_PULLUP`. Le PCINT (Pin Change Interrupt) est actif sur ce groupe de broches — aucune interruption externe INT0/INT1 n'est disponible sur D10, d'où l'utilisation du PCINT0.

> **ℹ️ Note sur D7 (buzzer) :** Le WT-1205 est un transducteur magnétique **passif** (pas d'oscillateur interne). Il est piloté par `tone(7, 440)` / `noTone(7)`. Câblage recommandé : D7 → résistance 1 kΩ → base BC547, collecteur → buzzer → 5 V, émetteur → GND.

> **ℹ️ Note sur A0 (contraste LCD) :** Utilisée en sortie numérique. `LOW` (0 V) = afficheur allumé, `HIGH` (5 V) = afficheur éteint. Allumé par défaut au démarrage.

---

## Fonctionnement

### Démarrage
- Au démarrage (et après chaque fin de session), le système entre en état **EN ATTENTE**.
- Le LCD affiche `Appuyez pour / demarrer...`.
- Un appui sur le **bouton** (`D8`) lance la session, démarre le chronomètre et émet un **bip court** (200 ms).

### Comptage
- Chaque **front descendant** (signal actif bas) détecté sur `D10` incrémente le compteur d'une unité.
- Le comptage repose sur une **machine d'états à 3 niveaux** (IDLE → ACTIVE → COOLDOWN) pour éviter tout double comptage lié aux perturbations EMI du buzzer.
- La **ligne 1** du LCD affiche le compteur total et le **taux d'impulsions sur la dernière fenêtre de 10 secondes**.
- La **ligne 2** du LCD affiche le temps écoulé (format `MM:SS`).

### Taux d'impulsions / 10 s
- Toutes les **10 secondes**, le taux est calculé et affiché à côté du total sur la ligne 1.
- Il est remis à zéro à chaque nouvelle fenêtre et lors d'un reset.

### Buzzer
- Le buzzer **WT-1205** sonne à **440 Hz** tant que l'entrée piezo est à l'état bas (impulsion active).
- Un **bip court** (200 ms) est émis au départ de la session.
- Un **bip long** (3 secondes) est émis en fin de session.
- Le buzzer est piloté hors ISR (boucle principale) pour éviter les perturbations sur le comptage.

### Décompte sonore (15 dernières secondes)
- À partir de **15 s restantes**, des bips courts (80 ms) s'accélèrent progressivement :

| Temps restant | Intervalle entre bips |
|---|---|
| 15 s – 10 s | 1 bip / seconde |
| 10 s – 5 s | 1 bip / 500 ms |
| < 5 s | 1 bip / 250 ms |

- Le décompte est interrompu si la session est réinitialisée.

### Machine d'états anti-double-comptage (piezo)

```
              front ↓               front ↑          50 ms écoulés
  IDLE ─────────────────► ACTIVE ─────────► COOLDOWN ───────────────► IDLE
 (compte +1)               (attend la fin     (bloque EMI du buzzer)
                            de l'impulsion)
```

### Reset
- Un appui bouton pendant le comptage **annule la session** et retourne en EN ATTENTE.
- Après une fin de session (LED allumée), un appui retourne aussi en EN ATTENTE.
- Anti-rebond logiciel : détection du front stable sur 50 ms via variable `stableButtonState`.

### Arrêt automatique à 2 minutes
- Après **120 secondes**, le comptage s'arrête automatiquement.
- La **LED** (`D9`) s'allume, un bip de 3 secondes retentit, et le **score** s'affiche.

### Score

| Impulsions totales | Score |
|---|---|
| 0 – 10 | 25 / 100 |
| 11 – 20 | 50 / 100 |
| 21 – 30 | 75 / 100 |
| ≥ 31 | 100 / 100 |

---

## Diagramme d'états principal

```
  Démarrage
      │
      ▼
┌────────────┐  Appui bouton  ┌──────────────────┐  120 s écoulées  ┌──────────────┐
│ EN ATTENTE │───────────────►│   EN COMPTAGE    │────────────────►│   TERMINÉ    │
│            │                │  (LED éteinte)   │                 │ (LED allumée)│
└────────────┘◄───────────────└──────────────────┘                 └──────┬───────┘
      ▲           Appui bouton (reset)                                     │
      └─────────────────────────────────────────────────────────────────── ┘
                                                               Appui bouton
```

---

## Affichage LCD

**EN ATTENTE :**
```
┌────────────────┐
│ Appuyez pour   │
│ demarrer...    │
└────────────────┘
```

**EN COMPTAGE :**
```
┌────────────────┐
│I:00042  /10:07 │   ← total (I:) + taux fenêtre 10 s (/10:)
│Temps :  01:23  │   ← chronomètre MM:SS
└────────────────┘
```

**TERMINÉ :**
```
┌────────────────┐
│I:00028  /10:03 │   ← valeurs figées
│Score :   75/100│   ← score calculé sur le total
└────────────────┘
```

---

## Structure du projet

```
arduino-piezo-counter/
├── README.md
├── piezo_counter/
│   └── piezo_counter.ino   # Sketch principal
└── docs/
    └── schema_cablage.png  # Schéma de câblage (Fritzing ou KiCad)
```

---

## Dépendances

- Bibliothèque **LiquidCrystal** (incluse dans l'IDE Arduino, aucune installation requise)

---

## Compilation & Téléversement

1. Ouvrir `piezo_counter/piezo_counter.ino` dans l'IDE Arduino (≥ 1.8) ou Arduino IDE 2.
2. Sélectionner la carte : **Arduino Uno**.
3. Sélectionner le bon port COM/tty.
4. Cliquer sur **Téléverser**.

> Aucun conflit de broche avec `D10` lors du téléversement — la carte peut rester câblée.

---

## Licence

Ce projet est distribué sous licence **MIT**. Voir le fichier `LICENSE` pour plus de détails.
