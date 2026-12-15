"""Generate reference WAV and point labels locally. Run in an empty test directory."""
import wave
import numpy as np
from music21 import corpus, chord

rate = 44100
import sys
score = corpus.parse('bach/bwv' + (sys.argv[1] if len(sys.argv)>1 else '269'))
duration = float(score.highestTime) * .5
samples = np.zeros(round(rate * duration))
for voice in score.parts:
    for event in voice.flatten().notes:
        start = round(float(event.offset) * rate * .5)
        length = round(float(event.quarterLength) * rate * .5)
        t = np.arange(length) / rate
        phase = 2*np.pi*event.pitch.frequency*t
        env = np.minimum(1,t*80)*np.clip((length/rate-t)*30,0,1)
        samples[start:start+length] += .11*env*(np.sin(phase)+.35*np.sin(2*phase)+.18*np.sin(3*phase))
with open('bach.txt','w') as f:
    for c in score.chordify().flatten().getElementsByClass(chord.Chord):
        if not (c.isMajorTriad() or c.isMinorTriad()):
            continue
        mid = float(c.offset + c.quarterLength/2)*.5
        print(mid,c.root().pitchClass,int(c.isMinorTriad()),c.bass().pitchClass,file=f)
rng = np.random.default_rng(42)
for dense in (False, True):
    if dense:
        samples[5292:] += .24*samples[:-5292]
        t = np.arange(len(samples))/rate
        samples += .1*np.sin(2*np.pi*523.25*t + .4*np.sin(32*t))
        samples += .24*rng.normal(size=len(t))*np.exp(-45*(t%.5))
    with wave.open('dense.wav' if dense else 'bach.wav','wb') as out:
        out.setparams((1,2,rate,0,'NONE','uncompressed'))
        out.writeframes((np.clip(samples,-1,1)*32767).astype('<i2').tobytes())
