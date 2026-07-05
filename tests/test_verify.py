"""Tests for the independent verifier's plain-Python quantile (the recompute path must be correct
on its own, since it is what guards the headline)."""
from __future__ import annotations

import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "tools"))

from verify import quantile  # noqa: E402


def test_quantile_known_values() -> None:
    xs = [float(i) for i in range(1, 101)]
    assert abs(quantile(xs, 0.5) - 50.5) < 1e-9
    assert quantile(xs, 0.0) == 1.0
    assert quantile(xs, 1.0) == 100.0
    assert abs(quantile(xs, 0.99) - 99.01) < 1e-9


def test_quantile_single_and_unsorted() -> None:
    assert quantile([42.0], 0.5) == 42.0
    assert abs(quantile([3.0, 1.0, 2.0], 0.5) - 2.0) < 1e-9


def test_quantile_matches_cpp_type7() -> None:
    # same type-7 definition as the C++ stats core, so both recompute paths agree
    xs = [10.0, 20.0, 30.0, 40.0]
    assert abs(quantile(xs, 0.25) - 17.5) < 1e-9
