#!/usr/bin/env bash
# Behavioural parity check: runs the Python reference simulator and the C
# simulator with the same arguments and compares their output and CSV logs
# byte for byte. Run from the repository root after `make -C c sim`:
#
#     bash c/tools/parity.sh
#
# Exit code 0 = identical, 1 = a difference (shown with diff).
set -u

PYTHON=${PYTHON:-python3}
C_SIM=c/build/petcare_sim
[ -x "$C_SIM" ] || C_SIM=c/build/petcare_sim.exe
OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT

scenarios=(
    "--hours 24"
    "--hours 12 --fault temp_sensor_dead@6"
    "--hours 6 --fault heater_stuck_on@1"
    "--hours 2 --fault filter_clogged@1"
    "--hours 8 --fault heater_stuck_on@2 --fault filter_clogged@5"
    "--hours 30 --fault humidity_sensor_dead@3 --fault heater_stuck_on@20 --fault filter_clogged@10"
)

status=0
i=0
for args in "${scenarios[@]}"; do
    i=$((i + 1))
    # shellcheck disable=SC2086  # word splitting of $args is intended
    PYTHONPATH=src "$PYTHON" -m petcare simulate $args --log "$OUT/py$i.csv" > "$OUT/py$i.out"
    py_exit=$?
    # shellcheck disable=SC2086
    "$C_SIM" simulate $args --log "$OUT/c$i.csv" > "$OUT/c$i.out"
    c_exit=$?
    result=same
    if [ "$py_exit" != "$c_exit" ]; then
        echo "exit codes differ: python=$py_exit c=$c_exit"
        result=DIFFERENT
    fi
    if ! diff "$OUT/py$i.out" "$OUT/c$i.out"; then
        result=DIFFERENT
    fi
    if ! cmp -s "$OUT/py$i.csv" "$OUT/c$i.csv"; then
        echo "CSV logs differ:"
        diff "$OUT/py$i.csv" "$OUT/c$i.csv" | head -n 10
        result=DIFFERENT
    fi
    echo "[$result] simulate $args  (exit $c_exit)"
    [ "$result" = same ] || status=1
done

if [ "$status" = 0 ]; then
    echo "PARITY OK: Python and C simulators agree"
else
    echo "PARITY FAILED"
fi
exit "$status"
