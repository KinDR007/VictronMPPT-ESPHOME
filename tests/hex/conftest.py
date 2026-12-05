"""Puts the repository root on sys.path so `tools.vedirect_hex` imports."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
