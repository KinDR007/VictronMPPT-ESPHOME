#!/usr/bin/env bash
# Developer helper for the VE.Direct HEX work (tools/vedirect_hex, tests/hex).
# Usage: tools/hex-dev.sh <setup|test|cpp|e2e|gen|config|compile <device>|cli ...>
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VENV="$ROOT/.venv-hex"
PY="$VENV/bin/python"
cd "$ROOT"

need_venv() {
  [[ -x "$PY" ]] || { echo "run: tools/hex-dev.sh setup" >&2; exit 1; }
}

secrets() {
  [[ -f tests/hex/secrets.yaml ]] || printf 'wifi_ssid: ssid\nwifi_password: password\n' > tests/hex/secrets.yaml
}

case "${1:-}" in
  setup)
    python3 -m venv "$VENV"
    "$VENV/bin/pip" install -q -r tools/requirements-hex.txt
    echo "venv ready: $VENV"
    ;;
  test)
    need_venv
    shift
    "$PY" -m pytest -q tests/hex "$@"
    ;;
  cpp)
    # C++ unit tests of components/victron, run like the CI job cpp-unit-tests
    ESPHOME_DEV="$ROOT/.esphome-dev"
    [[ -d "$ESPHOME_DEV" ]] || git clone -q --depth 1 -b dev https://github.com/esphome/esphome.git "$ESPHOME_DEV"
    if [[ ! -x "$ESPHOME_DEV/venv/bin/python" ]]; then
      python3 -m venv "$ESPHOME_DEV/venv"
      "$ESPHOME_DEV/venv/bin/pip" install -q -r "$ESPHOME_DEV/requirements.txt" -r "$ESPHOME_DEV/requirements_test.txt"
      "$ESPHOME_DEV/venv/bin/pip" install -q -e "$ESPHOME_DEV"
    fi
    rsync -a --delete components/victron/ "$ESPHOME_DEV/esphome/components/victron/"
    rsync -a --delete tests/components/victron/ "$ESPHOME_DEV/tests/components/victron/"
    cd "$ESPHOME_DEV"
    ASAN_OPTIONS=detect_leaks=0 venv/bin/python script/cpp_unit_test.py victron
    ;;
  e2e)
    # The component built for the host platform against the Python simulator (pseudo terminal)
    need_venv
    command -v esphome >/dev/null || { echo "esphome not installed" >&2; exit 1; }
    dir="$ROOT/tests/hex/e2e"
    work="$dir/.run"
    mkdir -p "$work"
    # The host UART accepts only /dir/name ports
    link="/tmp/vedirect-hex-e2e"
    yaml="$dir/host-mppt.yaml"
    esphome -s port "$link" compile "$yaml" > "$work/build.log" 2>&1 || { tail -30 "$work/build.log"; exit 1; }
    program="$dir/.esphome/build/hex-e2e-mppt/.pioenvs/hex-e2e-mppt/program"
    "$PY" -u -m tools.vedirect_hex simulate smartsolar-mppt-75-15 -v > "$work/simulator.log" 2>&1 &
    sim=$!
    trap 'kill $sim 2>/dev/null || true' EXIT
    for _ in $(seq 50); do grep -q "Pseudo terminal:" "$work/simulator.log" && break; sleep 0.1; done
    pty=$(sed -n 's/^Pseudo terminal: //p' "$work/simulator.log")
    [[ -n "$pty" ]] || { cat "$work/simulator.log"; exit 1; }
    ln -sf "$pty" "$link"
    "$program" > "$work/device.log" 2>&1 &
    dev=$!
    sleep "${E2E_SECONDS:-16}"
    kill $dev 2>/dev/null || true
    wait $dev 2>/dev/null || true
    status=0
    while IFS= read -r pattern; do
      [[ -z "$pattern" || "$pattern" == \#* ]] && continue
      if grep -Eq -- "$pattern" "$work/device.log"; then echo "OK   $pattern"; else echo "FAIL $pattern"; status=1; fi
    done < "$dir/host-mppt.expect"
    [[ $status -eq 0 ]] || echo "logs: $work/device.log $work/simulator.log"
    exit $status
    ;;
  gen)
    need_venv
    "$PY" -m tools.vedirect_hex gen-emulator
    "$PY" -m tools.vedirect_hex gen-catalogue
    ;;
  config)
    command -v esphome >/dev/null || { echo "esphome not installed" >&2; exit 1; }
    secrets
    status=0
    for yaml in tests/hex/fake-hex-*.yaml; do
      if esphome config "$yaml" >/dev/null 2>&1; then echo "OK   $yaml"; else echo "FAIL $yaml"; status=1; fi
    done
    # Component examples in the repository root, built from the local component
    [[ -f secrets.yaml ]] || { printf 'wifi_ssid: ssid\nwifi_password: password\nmqtt_host: 127.0.0.1\nmqtt_username: user\nmqtt_password: password\n' > secrets.yaml; trap 'rm -f secrets.yaml' EXIT; }
    for yaml in *-example*.yaml; do
      if esphome -s external_components_source components config "$yaml" >/dev/null 2>&1; then echo "OK   $yaml"; else echo "FAIL $yaml"; status=1; fi
    done
    # Configurations that must be rejected with the message in their first line
    for yaml in tests/hex/configs/invalid-*.yaml; do
      expect=$(sed -n '1s/^# expect: //p' "$yaml")
      out=$(esphome config "$yaml" 2>&1) && { echo "FAIL $yaml (accepted)"; status=1; continue; }
      if grep -qF -- "$expect" <<< "$out"; then echo "OK   $yaml"; else echo "FAIL $yaml (no '$expect')"; status=1; fi
    done
    exit $status
    ;;
  compile)
    [[ -n "${2:-}" ]] || { echo "usage: $0 compile <device>, e.g. orion-xs" >&2; exit 1; }
    yaml="tests/hex/fake-hex-$2.yaml"
    [[ -f "$yaml" ]] || { echo "no such emulator: $yaml" >&2; exit 1; }
    secrets
    esphome compile "$yaml"
    ;;
  cli)
    need_venv
    shift
    "$PY" -m tools.vedirect_hex "$@"
    ;;
  *)
    sed -n '2,3p' "$0" | sed 's/^# //'
    exit 1
    ;;
esac
