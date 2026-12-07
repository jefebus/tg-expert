#!/usr/bin/env python3
"""Synthetic recording of a watch for screenshots (tools/design/screenshot.sh).

28800 bph, +5 s/d, a small beat error, three sound bursts per beat, 90 s,
48 kHz mono WAV. Not a test input: the regression corpus is tests/corpus.

    python3 tools/design/ticks.py watch.wav
"""
import numpy as np, wave, sys
sr=48000; dur=90; bph=28800; f=bph/3600.0
rate_err=5/86400.0  # +5 s/d
period=1.0/f/(1+rate_err)
n=int(sr*dur); x=np.zeros(n); rng=np.random.default_rng(1)
t=0.05; k=0
def burst(at, amp, length, freq):
    i=int(at*sr); L=int(length*sr)
    if i+L>=n: return
    tt=np.arange(L)/sr
    x[i:i+L]+=amp*np.exp(-tt/(length/5))*np.sin(2*np.pi*freq*tt+rng.uniform(0,6))*(1+0.3*rng.standard_normal(L))
while t<dur-0.1:
    be=0.0001 if k%2 else -0.0001
    s=t+be
    burst(s,0.25,0.002,5000); burst(s+0.0065,0.6,0.004,3500); burst(s+0.0115,0.9,0.005,3000)
    t+=period; k+=1
x+=0.003*rng.standard_normal(n)
x=np.clip(x/np.max(np.abs(x))*0.8,-1,1)
w=wave.open(sys.argv[1],'wb'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(sr)
w.writeframes((x*32767).astype('<i2').tobytes()); w.close()
