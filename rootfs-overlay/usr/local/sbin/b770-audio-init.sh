#!/bin/sh
# Initialize MSM8916 WCD speaker default mixer route on card 0 (L+R mono downmix)
if [ -e /dev/snd/controlC0 ] && command -v amixer >/dev/null 2>&1; then
  amixer -c 0 cset name='RX3 MIX1 INP1' 'RX1' >/dev/null 2>&1 || true
  amixer -c 0 cset name='RX3 MIX1 INP2' 'RX2' >/dev/null 2>&1 || true
  amixer -c 0 cset name='RX3 Digital Volume' 84 >/dev/null 2>&1 || true
  amixer -c 0 cset name='RX3 Mute Switch' 0 >/dev/null 2>&1 || true
  amixer -c 0 cset name='SPK DAC Switch' 1 >/dev/null 2>&1 || true
  amixer -c 0 cset name='RX1 Digital Volume' 84 >/dev/null 2>&1 || true
  amixer -c 0 cset name='RX2 Digital Volume' 84 >/dev/null 2>&1 || true
fi
exit 0
