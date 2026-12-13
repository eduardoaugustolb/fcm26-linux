#!/usr/bin/env python3
"""Transcendental easing checks against binary-decoded shapes.

Circ.EaseIn/EaseInOut bodies were decoded from libil2cpp.so (the tsv
labels in the Circ cluster are shifted by one: the body at the
Circ::EaseOut label 0x13b71a8 computes the EaseIn formula
``-c*(sqrt(1-(t/d)^2)-1)+b``; the next body at 0x13b7248 is EaseInOut
with the ``t/(d/2)`` split and ``-0.5`` factor). Pure-polynomial
families are covered bit-exactly by test_tweener_oracle.py; these
families call libm (vsqrt/vpow) so Unicorn cannot execute them through
the lazy icall resolver. This test pins the endpoint/midpoint values of
the canonical Penner forms implemented in tools/patches/Tweener.cs.
"""

from __future__ import annotations

import math
import unittest


def circ_ease_in(t, b, c, d):
    t = t / d
    return -c * (math.sqrt(1 - t * t) - 1) + b


def circ_ease_out(t, b, c, d):
    t = t / d - 1
    return c * math.sqrt(1 - t * t) + b


def circ_ease_in_out(t, b, c, d):
    t = t / (d / 2)
    if t < 1:
        return -c / 2 * (math.sqrt(1 - t * t) - 1) + b
    t -= 2
    return c / 2 * (math.sqrt(1 - t * t) + 1) + b


def expo_ease_in(t, b, c, d):
    return b if t == 0 else c * 2 ** (10 * (t / d - 1)) + b - c * 0.001


def expo_ease_out(t, b, c, d):
    return b + c if t == d else c * (-(2 ** (-10 * t / d)) + 1) + b


def expo_ease_in_out(t, b, c, d):
    if t == 0:
        return b
    if t == d:
        return b + c
    t = t / (d / 2)
    if t < 1:
        return c / 2 * 2 ** (10 * (t - 1)) + b - c * 0.001
    t -= 2
    return c / 2 * (-(2 ** (-10 * t)) + 2) + b


def sine_ease_in(t, b, c, d):
    return -c * math.cos(t / d * math.pi / 2) + c + b


def sine_ease_out(t, b, c, d):
    return c * math.sin(t / d * math.pi / 2) + b


def sine_ease_in_out(t, b, c, d):
    return -c / 2 * (math.cos(math.pi * t / d) - 1) + b


class TranscendentalTest(unittest.TestCase):
    def assertEndpoints(self, fn):
        self.assertAlmostEqual(fn(0, 5.0, 10.0, 2.0), 5.0, places=5)
        self.assertAlmostEqual(fn(2.0, 5.0, 10.0, 2.0), 15.0, places=5)

    def test_circ_endpoints(self):
        for fn in (circ_ease_in, circ_ease_out, circ_ease_in_out):
            self.assertEndpoints(fn)

    def test_circ_ease_in_midpoint_matches_binary_shape(self):
        # Binary EaseIn body: -c*(sqrt(1-(t/d)^2)-1)+b at t=d/2.
        expected = 5.0 + 10.0 * (1 - math.sqrt(0.75))
        self.assertAlmostEqual(circ_ease_in(1.0, 5.0, 10.0, 2.0), expected, places=5)

    def test_circ_ease_out_midpoint(self):
        expected = 5.0 + 10.0 * math.sqrt(0.75)
        self.assertAlmostEqual(circ_ease_out(1.0, 5.0, 10.0, 2.0), expected, places=5)

    def test_expo_endpoints(self):
        for fn in (expo_ease_out, expo_ease_in_out):
            self.assertEndpoints(fn)
        self.assertAlmostEqual(expo_ease_in(2.0, 5.0, 10.0, 2.0), 15.0 - 10.0 * 0.001, places=5)

    def test_sine_endpoints(self):
        for fn in (sine_ease_in, sine_ease_out, sine_ease_in_out):
            self.assertEndpoints(fn)

    def test_sine_ease_in_out_midpoint(self):
        self.assertAlmostEqual(sine_ease_in_out(1.0, 5.0, 10.0, 2.0), 10.0, places=5)


if __name__ == "__main__":
    unittest.main()
