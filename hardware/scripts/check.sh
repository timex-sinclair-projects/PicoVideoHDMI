#!/bin/sh
# Run ERC and DRC with kicad-cli. erc.rpt and drc.rpt list everything; the exit
# code is non-zero on an ERC error or on any DRC violation. ERC warnings are
# reported but pass: the one expected warning is explained in README.md.
set -e
cd "$(dirname "$0")/.."
KC=${KICAD_CLI:-/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli}
"$KC" sch erc --output erc.rpt --severity-all pvhdmi.kicad_sch
"$KC" sch erc --output erc-errors.rpt --severity-error --exit-code-violations pvhdmi.kicad_sch
"$KC" pcb drc --output drc.rpt --severity-all --exit-code-violations pvhdmi.kicad_pcb
echo "ERC (no errors) and DRC clean"
