"""Synthesize the turbine bed and boot strikes. Run with Python 3 before import_flight.py."""
from array import array
import math
from pathlib import Path
import random
import sys
import wave

stage = Path(__file__).resolve().parents[3] / 'Saved/Survivor/Flight'
stage.mkdir(parents=True, exist_ok=True)
rate = 32000
rng = random.Random(779913)
tau = math.tau
sin, exp = math.sin, math.exp


def write(label, samples):
    gain = 26500 / max(abs(s) for s in samples)
    data = array('h', (int(s*gain) for s in samples))
    if sys.byteorder == 'big':
        data.byteswap()
    with wave.open(str(stage / ('S_Flight_'+label+'.wav')), 'wb') as out:
        out.setparams((1, 2, rate, 0, 'NONE', 'not compressed'))
        out.writeframes(data.tobytes())


def air():
    # The final second continues into the first with a crossfade for sample-accurate looping.
    out = []
    deep = broad = hiss = 0.
    for i in range(7*rate):
        t = i/rate
        noise = rng.uniform(-1, 1)
        deep += .025*(noise-deep)
        broad += .22*(noise-broad)
        hiss += .56*(noise-hiss)
        swirl = sin(t*tau/3)
        blade = sin(tau*t*132 + .3*swirl) + .36*sin(tau*t*399 + .4*swirl)
        out.append((.7*deep + .17*broad + .055*hiss)*(.91 + .09*swirl) + .029*blade)
    for i in range(rate):
        x = i/rate
        out[i] = out[i]*x + out[6*rate+i]*(1-x)
    return out[:6*rate]


def step(weight):
    body = 0.
    for i in range(rate//2):
        t = i/rate
        noise = rng.uniform(-1, 1)
        body += .105*(noise-body)
        heel = sin(tau*((112-weight*45)*t - t*t*38))
        grit = noise*exp(-48*t) + .75*body*exp(-18*t)
        scuff = noise*max(0., 1-abs(t-.09)*14)
        yield (1-exp(-1080*t))*(.63*heel*exp(-(28-weight*14)*t) + grit + .12*scuff)


write('Wind', air())
write('Land', list(step(0.)))
write('Impact', list(step(1.)))
