"""Render five 16-bar looping boss cues with Python 3 and NumPy."""
from pathlib import Path
import wave
import numpy as np

SR = 32000
# BPM, root, progression, syncopated lead, bass attacks, kick
scores = {
    'newton': (122, 38, [0, 5, 0, 7, 3, 5, 8, 7], [12,15,17,19,22,19,18,17], [0,3,6,8,11,14], [0,6,8,11]),
    'pauli': (136, 35, [0, 1, 0, 6, 0, 8, 5, 7], [19,12,18,12,17,15,13,12], [0,2,5,7,10,13,15], [0,3,7,10,14]),
    'singularity': (108, 36, [0,-2,-4,-5,0,3,1,-2], [24,22,19,15,14,10,7,3], [0,6,10,12], [0,7,10]),
    'maxwell': (148, 40, [0,3,5,6,7,5,3,-2], [7,10,12,15,19,15,12,10], [0,2,4,6,9,11,14], [0,4,8,12]),
    'laplace': (158, 34, [0,0,8,5,0,1,8,7], [12,13,19,24,22,19,18,13], [0,3,4,6,8,10,12,15], [0,2,6,8,11,14])
}

def render(index, name, score):
    bpm, root, chords, melody, bass, kick = score
    rng = np.random.default_rng(124+index)
    tick = SR*15/bpm
    buf = np.zeros(round(256*tick))
    def play(step, length, amp, voice, key=0):
        start = round(step*tick)
        t = np.arange(round(length*tick))/SR
        f = 440*2**((key-69)/12)
        p = 2*np.pi*f*t
        if voice == 'kick':
            w = np.sin(2*np.pi*(49*t+2.3*(1-np.exp(-56*t))))*np.exp(-15*t)
        elif voice in ('snare','hat'):
            noise = np.diff(rng.standard_normal(t.size+1))
            w = (noise*.3+np.sin(1130*t)*.5)*np.exp(-20*t) if voice=='snare' else noise*.18*np.exp(-43*t)
        elif voice == 'bass':
            w = np.tanh(1.6*np.sin(p+.42*np.sin(2*p)))*np.exp(-3*t)
        elif voice == 'keys':
            w = np.sin(p+1.4*np.sin(2*p)*np.exp(-18*t))*np.exp(-5*t)
        else:
            w = np.sin(p+.012*np.sin(33*t)+(.6+index*.23)*np.sin((index%3+1)*p)*np.exp(-6*t))
            w = (w+.24*np.sin(2.007*p))*np.exp(-3*t)
        w *= amp*np.minimum(t*500,1)*np.minimum((t[-1]-t)*55,1)
        # Wrap tails into the first measure for a sample-continuous loop.
        n = min(len(w),len(buf)-start)
        buf[start:start+n] += w[:n]
        buf[:len(w)-n] += w[n:]
    for bar in range(16):
        b = 16*bar
        k = root+chords[bar%8]
        for j in kick: play(b+j,2,.65,'kick')
        for j in ([8] if index==2 else [4,12]): play(b+j,2,.53,'snare')
        for j in range(0,16,2): play(b+j,1,.33 if j%4 else .18,'hat')
        if bar%4==3:
            for j in [13,14,15]: play(b+j,.9,.18+(j-13)*.1,'snare')
        for i,j in enumerate(bass):
            play(b+j,1.85,.37,'bass',k+[0,12,7,0,10,7,12,3][i])
        for j in ([0,10] if index==2 else [2,7,10]):
            for tone in [15,19,22,26]: play(b+j,4,.095,'keys',k+tone)
        for i,j in enumerate(([0,3,6,10,12] if bar%2==0 else [2,4,7,11])):
            note = root+12+melody[(i+bar*3)%8]
            if bar>=8: note+=12 if i%2 else -5
            play(b+j,2.8,.165,'lead',note)
            if bar%4!=3: play(b+j+3,2.2,.044,'lead',note)
    buf = np.tanh(buf*1.3)
    pcm = (buf/np.max(abs(buf))*27200).astype('<i2')
    with wave.open(str(Path('assets/audio/bgm')/(name+'.wav')), 'wb') as out:
        out.setparams((1,2,SR,0,'NONE',''))
        out.writeframes(pcm.tobytes())
    print(name,round(len(buf)/SR,2), round(np.std(pcm),1))

if __name__=='__main__':
    for i,(name,score) in enumerate(scores.items()):
        render(i,name,score)
