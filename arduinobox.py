#!/usr/bin/env python3
# Copyright (C) 2013-2016 Florian Festi
#
#   This program is free software: you can redistribute it and/or modify
#   it under the terms of the GNU General Public License as published by
#   the Free Software Foundation, either version 3 of the License, or
#   (at your option) any later version.
#
#   This program is distributed in the hope that it will be useful,
#   but WITHOUT ANY WARRANTY; without even the implied warranty of
#   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#   GNU General Public License for more details.
#
#   You should have received a copy of the GNU General Public License
#   along with this program.  If not, see <http://www.gnu.org/licenses/>.

# source: coindisplay.py

from boxes import *

class Arduinobox(Boxes):
    """Arduinobox"""

    ui_group = "Misc"

    def __init__(self) -> None:
        Boxes.__init__(self)

        self.addSettingsArgs(edges.FingerJointSettings)
#       self.buildArgParser("outside", x=200, y=40, h=300)
        self.buildArgParser("outside", x=110, y=80, h=52)


    def side(self, y, h, diameter=21.0):
        print("side : ", y, h, diameter)
        self.hole(y, h, diameter/2)

    def vis(self, x, y):
        """
            référence : carte vue de dessus avec le connecteur USB à droite
            P1 en bas à gauche 
            P2 en bas à droite
            P3 en haut à gauche
            P4 en haut a droite
        """

        x1 = 15
        x2 = x1 + 50.8
        x3 = x1
        x4 = x1 + 50.8 + 1.3

        y1 = 30
        y2 = y1 - 15.2
        y3 = y1 + 27.9
        y4 = y1 + 27.9 + 5.1

        r = 3.2 / 2.0

        print("DESSOUS :", x, y)
        self.hole(x1, y1, r)
        self.hole(x2, y2, r)
        self.hole(x3, y3, r)
        self.hole(x4, y4, r)

    def usb(self, y, h):
        """
            découpe un rectangle pour le passage du connecteur USB
            la référence est vue de l'intérieur du boitier
        """

        t = self.thickness
        usb_y = 12 + 1
        usb_h = 12

        self.rectangularHole(t+40+usb_y/2, 2+usb_h/2, usb_y, usb_h, 2)

        self.hole(t+15, 4+usb_h/2, 3)


    def lcd(self, x, y):
        """
            découpe 70x25 mm
        """
        r = 3.2/2
        t = self.thickness
        x1 = t + 16 - 2 -0.5
        x2 = x1 + 70 + 4 + 1
        y1 = t + 18 - 2 - 0.5
        y2 = y1 + 25 + 4 + 1

        print("LCD : X1=", x1, y1)
        print("LCD : X2=", x2, y2)

        self.rectangularHole(t+16+70/2, t+18+25/2, 72, 26, 2)
        self.hole(x1, y1, r)
        self.hole(x1, y2, r)
        self.hole(x2, y1, r)
        self.hole(x2, y2, r)

        self.hole(t+49, t+56, 3)


    def render(self):
        x, y, h = self.x, self.y, self.h

        print("EPAISSEUR :", self.thickness)

        if self.outside:
            x = self.adjustSize(x)
            y = self.adjustSize(y)
            h = self.adjustSize(h)

        t = self.thickness

        d2 = edges.Bolts(2)
        d3 = edges.Bolts(3)

        d2 = d3 = None

        print("x, y, h, t : ", x, y, h, t)

        f0 = [0.0, 0.0, 0.0, 0.0]                                     # bas, droit, haut, gauche
        f1 = [20.0, 0.0, 20.0, 0.0]                                   # bas, droit, haut, gauche

        leftside = [lambda: self.side(y/2, t+h/2)]

#       self.flangedWall(x, y, "FFFF", f0, callback=[lambda: self.vis(x, y)], move="right", label="Dessous")
#       self.flangedWall(y, h, "fFfF", f0, move="up", label="Coté gauche")
        self.flangedWall(y, h, "fFfF", f0, callback=[lambda: self.usb(y, h)], move="right", label="Coté droit")

#       self.flangedWall(x, h, "ffff", f0, move="right", label="Avant")
#       self.flangedWall(x, h, "ffff", f0, move="right", label="Arrière")
        self.flangedWall(x, y, "FFFF", f0, callback=[lambda: self.lcd(x, y)], move="right", label="Dessus")

