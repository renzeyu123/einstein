"""Side Eye — original stereo jazz-funk cue. Run with Python 3 to rebuild intro.wav."""
from array import array
from math import exp, pi, sin, tanh
from pathlib import Path
from random import Random
import wave

rate = 44100
frames = round(7.2 * rate)
rng = Random(27)
left, right = [0.] * frames, [0.] * frames
tau = 2 * pi


def render(start, length, pan, signal):
    offset = round(start * rate)
    count = min(frames-offset, round(length*rate))
    for i in range(count):
        value = signal(i/rate)*min(1, i/40, (count-i)/150)
        left[offset+i] += value*(1-pan)
        right[offset+i] += value*(1+pan)


def note(at, key, duration, level, voice, pan=0):
    hz = 440*2**((key-69)/12)

    def synth(t):
        a = tau*hz*t
        if voice == 'bass':
            # Short, bright pick transient over a sustained fingered fundamental.
            a += .68*(1-exp(-t*130))
            tone = sin(a)+.43*sin(2*a)+.17*sin(3*a)+.31*exp(-27*t)*sin(6*a)
            return level*tanh(tone*1.4)*exp(-2.8*t)
        if voice == 'keys':
            return level*exp(-4*t)*sin(a+.8*exp(-13*t)*sin(2*a))
        # Brass scoop, then a small vibrato and a quick mute.
        a += 1.3*exp(-65*t)+.09*sin(34*t)
        tone = sin(a+.64*sin(a))+.34*sin(2*a)+.24*sin(3*a)+.14*sin(5*a)
        return level*min(1,t/.019)*exp(-2*t)*tone

    render(at,duration,pan,lambda t: synth(t)*min(1,(duration-t)/.032))


def chord(at, keys, length, voice='keys', level=.062):
    for i,key in enumerate(keys):
        note(at+i*.004,key,length,level,voice,(-.32,.22,-.12,.34)[i])


def drum(at, kind, gain=1):
    last = 0.

    def sound(t):
        nonlocal last
        noise = rng.uniform(-1,1)
        high, last = noise-last, noise
        if kind == 'kick':
            return .52*exp(-15*t)*sin(tau*(52*t+2.7*(1-exp(-52*t))))+.09*noise*exp(-280*t)
        if kind == 'snare':
            return .23*exp(-25*t)*sin(tau*182*t)+.24*exp(-18*t)*noise+.07*high*exp(-10*t)
        if kind == 'clack':
            return .13*exp(-72*t)*(sin(3210*t)+sin(5311*t)+sin(9014*t)+noise)
        return .068*high*exp((-16 if kind=='open' else -68)*t)
    render(at,.34,.26 if kind in ('hat','open') else 0,lambda t: gain*sound(t))


# Dice pickup, then three sharply cut panels. Leave the sideways glance silent.
for t in (.38,.625):
    drum(t,'clack')
    drum(t,'kick',.65)
for t,key in [(.38,38),(.625,45),(.85,50),(1.13,48),(1.23,45),(1.51,41),(1.61,38),(1.8,50)]:
    note(t,key,.14,.21,'bass')
for t,keys in [(.85,[53,60,64,69]),(1.23,[55,60,64,72]),(1.61,[57,61,67,70])]:
    drum(t,'kick')
    drum(t+.19,'hat')
    chord(t,keys,.25)
    chord(t,keys[1:],.132,'horn',.073)
drum(1.89,'snare',.68)

# Four beats per bar. Tongue accent at 3.13, title hit exactly at 5.15.
def beat(b):
    return 3.13+.505*b

for b in (0,.75,1.5,2,2.75,3.5,4,4.75,5.5,6,7):
    drum(beat(b),'kick',1 if b%1==0 else .65)
for b in (1,3,5,7):
    drum(beat(b)+.008,'snare')
for i in range(15):
    drum(beat(i/2)+.009*(i%2),'open' if i in (0,7,12) else 'hat',.65+.24*(i%2))
for t in (4.12,4.59,4.76,4.93):
    drum(t,'clack',.8)
for b,key,length in [(0,38,.54),(.75,45,.2),(1,50,.24),(1.5,48,.38),
                     (2,43,.44),(2.75,46,.2),(3,45,.29),(3.5,37,.27),(3.75,36,.2),
                     (4,38,.63),(4.75,45,.2),(5,50,.22),(5.5,48,.3),
                     (6,43,.42),(6.5,45,.34),(7,38,.83)]:
    note(beat(b),key,.505*length,.223,'bass')
for b,keys in [(0,[53,60,64,69]),(1.5,[53,60,64,69]),(2,[53,59,64,69]),
               (3,[55,61,65,70]),(4,[53,60,64,69]),(5.5,[53,60,64,69]),
               (6,[53,59,64,69]),(7,[53,59,64,69])]:
    chord(beat(b),keys,.41 if b in (4,7) else .21)
for b,keys,d in [(0,[57,65,76],.21),(.75,[60,69,77],.11),(1,[57,65,76],.18),
                 (1.5,[55,64,72],.14),(2,[59,65,74],.26),(3,[58,64,73],.16),
                 (3.5,[61,67,76],.11),(4,[62,69,77],.37),(5,[60,67,76],.13),
                 (5.5,[57,64,72],.16),(6,[59,65,74],.18),(6.5,[61,67,76],.12),
                 (7,[62,69,74],.31)]:
    chord(beat(b),keys,d,'horn',.084)

# Short stereo room reflections. No tail across the comic pause or menu cut.
pcm = array('h')
for i in range(frames):
    gain = min(1,(frames-i)/7400)
    for direct,other in ((left,right),(right,left)):
        x = direct[i]
        if i>=3850:
            x += .115*other[i-1730]+.062*direct[i-2680]+.04*other[i-3850]
        pcm.append(round(16000*gain*tanh(1.25*x)))
with wave.open(str(Path(__file__).resolve().parents[1]/'assets/audio/intro.wav'),'wb') as out:
    out.setparams((2,2,rate,0,'NONE',''))
    out.writeframes(pcm.tobytes())
