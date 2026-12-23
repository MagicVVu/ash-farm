"""Synthesize short, dry first-person cues with the Python standard library.
Run offline with Python 3. No samples, instrument libraries or plugins needed.
"""
from array import array
from math import cos, exp, log10, sin, sqrt, tanh, tau
from pathlib import Path
from random import Random
import argparse
import sys
import wave

RATE = 24000
OUT = Path(__file__).resolve().parents[2] / "ArtSource/Arsenal/Audio"


class Cue:
    def __init__(self, name, seconds):
        self.name = name
        self.rng = Random("Greyline/" + name)
        self.samples = [0.0]*round(RATE*seconds)

    def layer(self, at, level, attack, decay, hz, end_hz=None, glide=.03, q=None, pulse=0):
        """Apply an attack and exponential release to a chirp or band of air.
        A swept biquad shapes white noise when a bandwidth is requested.
        """
        start = round(at*RATE)
        phase = p1 = p2 = x1 = x2 = 0.
        end = end_hz if end_hz is not None else hz
        frames = min(len(self.samples)-start, round(RATE*(attack+decay*8)))
        for i in range(frames):
            t = i/RATE
            env = sin(.25*tau*min(1,t/attack))**2 * exp(-max(0,t-attack)/decay)
            omega = tau*(end+(hz-end)*exp(-t/glide))/RATE
            if q is None:
                phase += omega
                sample = sin(phase)
            else:
                x = self.rng.uniform(-1,1)
                a = sin(omega)/(2*q)
                y = (a*(x-x2)+2*cos(omega)*p1-(1-a)*p2)/(1+a)
                x2,x1,p2,p1 = x1,x,p1,y
                sample = y*sqrt((1+a)/a)
            if pulse:
                sample *= .8+.2*sin(tau*pulse*t)
            self.samples[start+i] += level*env*sample

    def latch(self, at, amp, pitch=1):
        # Split contact of the catch, followed by the body of the tool.
        self.layer(at,.87*amp,.00026,.006,3100*pitch,q=.81)
        self.layer(at+.001,.61*amp,.0005,.011,1130*pitch,q=1.5)
        self.layer(at+.002,.28*amp,.0005,.015,380*pitch,282*pitch)
        self.layer(at+.001,.12*amp,.0003,.027,1591*pitch)
        self.layer(at+.004,.07*amp,.0003,.041,2467*pitch)
        self.layer(at+.011,.21*amp,.0003,.006,2010*pitch,q=1.8)

    def reflections(self, level):
        # Sparse short reflections only. The game controls perspective and volume.
        dry = self.samples.copy()
        for i,delay in enumerate((.018,.031,.047,.061,.092,.113,.148,.194)):
            n = round(delay*RATE)
            gain = level*exp(-i*.26)*(-1 if i%3==2 else 1)
            low = 0.
            for j in range(len(dry)-n):
                low += .32*(dry[j]-low)
                self.samples[j+n] += low*gain

    def write(self, peak):
        # Remove infrasonic rumble and taper cutoffs before quantizing.
        low = 0
        data = []
        for i,x in enumerate(self.samples):
            y = tanh(x)
            low += .007*(y-low)
            fade = min(1,(len(self.samples)-1-i)/(.035*RATE))
            data.append((y-low)*fade*fade)
        gain = peak/max(map(abs,data))
        pcm = array("h",(round(32767*x*gain) for x in data))
        assert pcm[0] == pcm[-1] == 0
        rms = sqrt(sum(x*x for x in pcm)/len(pcm))/32767
        if sys.byteorder == "big":
            pcm.byteswap()
        with wave.open(str(OUT/("S_"+self.name+".wav")), "wb") as file:
            file.setparams((1,2,RATE,len(data),"NONE","not compressed"))
            file.writeframes(pcm.tobytes())
        print(f"{self.name:<8} {len(data)/RATE:.3f}s  peak {20*log10(peak):.1f} dBFS  RMS {20*log10(rms):.1f} dBFS")


def rifle():
    c = Cue("Rifle",.42)
    # A sharp leading crack, a much lower pressure front and a short bolt return.
    c.layer(0,1.14,.0003,.008,4600,2020,.009,q=.67)
    c.layer(.001,1.11,.00038,.024,1170,427,.015,q=.79)
    c.layer(.0018,.84,.0009,.03,218,87,.008)
    c.layer(.003,1.1,.002,.042,260,146,.023,q=.74)
    c.layer(.018,.28,.002,.061,1094,373,.041,q=.88)
    c.latch(.042,.29,.88)
    c.latch(.076,.18,1.12)
    c.reflections(.27)
    c.write(.8)


def desert_eagle():
    c = Cue("DesertEagle",.63)
    # A single heavy report with two distinct metal contacts as the slide
    # travels back and returns. Leave headroom for environmental reflections.
    c.layer(0,1.16,.00028,.01,5020,2160,.01,q=.72)
    c.layer(.001,1.27,.00052,.029,1330,366,.021,q=.77)
    c.layer(.002,1.05,.0011,.049,180,71,.011)
    c.layer(.004,1.19,.002,.054,314,102,.029,q=.8)
    c.layer(.026,.35,.002,.082,776,270,.057,q=.83)
    c.latch(.046,.32,.68)
    c.latch(.103,.25,.97)
    c.reflections(.31)
    c.write(.84)


def rocket():
    c = Cue("Rocket",.98)
    c.latch(0,.71,.64)
    c.layer(.014,.93,.002,.032,1660,765,.021,q=.61)
    c.layer(.015,1.01,.003,.085,177,52,.024)
    c.layer(.018,1.29,.004,.119,375,93,.059,q=.7)
    c.layer(.025,.63,.033,.162,1590,238,.116,q=.78,pulse=34)
    c.layer(.049,.48,.06,.142,495,125,.206,q=2.2)
    c.layer(.077,.19,.071,.13,956,369,.192,q=7)
    c.reflections(.31)
    c.write(.89)


def laser():
    c = Cue("Laser",.54)
    # Discharge ringdown and turbulent plasma, followed by the relay reopening.
    c.layer(0,.54,.0004,.018,4871,1757,.016,q=.76)
    c.layer(.002,.56,.001,.052,1050,187,.018,q=1.91)
    c.layer(.002,.65,.002,.076,233,72,.032)
    for partial,amp in ((1,.47),(1.024,.23),(2.07,.17),(3.23,.09)):
        c.layer(.002,amp,.001,.066,1160*partial,159*partial,.038,pulse=77)
    c.layer(.012,.19,.004,.087,2360,410,.043,q=3.14)
    c.layer(.042,.14,.013,.112,416,249,.092,q=7)
    c.latch(.128,.17,.85)
    c.reflections(.21)
    c.write(.73)


def knife():
    c = Cue("Knife",.43)
    c.layer(0,.17,.026,.067,727,249,.081,q=.61)
    c.layer(.007,.38,.068,.051,1810,317,.068,q=.92)
    c.layer(.021,.47,.057,.044,514,94,.073,q=1.16)
    c.layer(.039,.21,.019,.027,4331,1035,.037,q=1.27)
    # Slight steel resonance without implying that the swing hit a target.
    for hz,level in ((1247,.047),(2177,.051),(3721,.032)):
        c.layer(.034,level,.014,.067,hz,hz*.92,.082)
    c.write(.53)


def reload():
    c = Cue("Reload",.96)
    c.latch(0,.46,1.1)
    c.layer(.026,.23,.033,.044,1700,448,.061,q=1.02)
    c.latch(.125,.34,.82)
    c.layer(.224,.16,.089,.059,582,1302,.057,q=.64)
    c.layer(.364,.31,.069,.021,682,2333,.064,q=1.8)
    c.latch(.453,.82,.67)
    c.layer(.458,.4,.001,.025,215,119,.032)
    c.latch(.485,.4,1.14)
    c.layer(.628,.23,.027,.039,1197,3089,.044,q=1.41)
    c.latch(.701,.57,.97)
    c.latch(.774,.79,.78)
    c.reflections(.1)
    c.write(.59)


def pickup():
    c = Cue("Pickup",.32)
    c.layer(0,.28,.032,.031,1565,516,.053,q=.78)
    c.latch(.041,.61,.92)
    c.latch(.088,.44,1.37)
    c.layer(.093,.14,.002,.02,572,331,.013)
    c.write(.46)


def heal():
    c = Cue("Heal",.71)
    # Injector seal, air release, and the spring-loaded safety cap reseating.
    c.latch(0,.63,1.28)
    c.layer(.028,.39,.008,.109,2938,1774,.163,q=1.13)
    c.layer(.051,.28,.041,.092,1079,469,.169,q=.94)
    c.layer(.087,.24,.055,.091,288,175,.096,q=1.25)
    c.layer(.241,.07,.07,.092,923,1447,.119,q=7)
    c.latch(.379,.47,1.56)
    c.latch(.438,.31,.79)
    c.write(.5)


if __name__ == "__main__":
    cues = {fn.__name__.title().replace("_",""):fn for fn in
            (rifle,rocket,laser,knife,reload,pickup,heal,desert_eagle)}
    parser = argparse.ArgumentParser()
    parser.add_argument("--cues",nargs="+",choices=cues)
    args = parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    for name in args.cues or cues:
        cues[name]()
