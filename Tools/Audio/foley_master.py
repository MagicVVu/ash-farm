"""Edit the recorded gameplay takes into mono SoundWave masters. Python 3.11."""
from array import array
from functools import lru_cache
import audioop
import hashlib
import math
from pathlib import Path
import re
import runpy
import sys
import wave
from player_effects import player_sounds

PROJECT = Path(__file__).resolve().parents[2]
ROOT = PROJECT / 'Saved/AshAudio/Foley'
GAME = ROOT / 'Game'
PREVIEW = ROOT / 'Preview'
RATE = 48000
BANK = re.findall(r'TEXT\("(\w+)"\)', (PROJECT / 'Source/AshFarm/Private/FoleyBank.h').read_text())


@lru_cache(None)
def source(name):
    with wave.open(str(ROOT / (name+'.wav'))) as f:
        assert f.getsampwidth() == 2 and f.getframerate() == RATE
        data = f.readframes(f.getnframes())
        if f.getnchannels() == 2:
            data = audioop.tomono(data, 2, .5, .5)
    return array('h', data)


def save(path, samples):
    with wave.open(str(path), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        f.writeframes(samples.tobytes())


def level(s, peak):
    return array('h', audioop.mul(s, 2, peak/max(1, audioop.max(s, 2))))


def trim(s):
    threshold = max(3, audioop.max(s, 2) * .008)
    indices = [i for i in range(0, len(s), 240) if audioop.max(s[i:i+240], 2) >= threshold]
    if not indices:
        raise ValueError("No signal in edit")
    return s[max(0, indices[0]-384):indices[-1]+3400]


def clip(name, start=0, end=100, pitch=1., reverse=False, slow=False):
    s = source(name)[round(start*RATE):round(end*RATE)]
    if reverse:
        s.reverse()
    s = trim(s)
    if slow:
        # Decelerate the recorded engine bed as its power drops away.
        state, output = None, array('h')
        for i in range(0, len(s), 480):
            rate = round(RATE*pitch*(1-.59*i/len(s)))
            block, state = audioop.ratecv(s[i:i+480], 2, 1, rate, RATE, state)
            output.frombytes(block)
        s = output
        for i, x in enumerate(s):
            s[i] = int(x*(1.-i/len(s))**.55)
    elif pitch != 1.:
        s = array('h', audioop.ratecv(s, 2, 1, round(RATE*pitch), RATE, None)[0])
    return level(s, 8100)


def layer(*entries):
    """Place recordings on a time line. Each tuple gives delay, relative gain and recording."""
    out = array('h')
    for delay, gain, s in entries:
        begin = round(delay*RATE)
        end = begin+len(s)
        if end > len(out):
            out.extend(array('h', [0])*(end-len(out)))
        out[begin:end] = array('h', audioop.add(out[begin:end], audioop.mul(s, 2, gain), 2))
    return out


def loop(s):
    # Splice the take across its tail so file wrap lands on adjacent source samples.
    n = min(round(RATE*.48), len(s)//4)
    join = array('h')
    for i in range(n):
        a = i/(n-1)*math.pi*.5
        join.append(round(s[i-n]*math.cos(a)+s[i]*math.sin(a)))
    return s[n:-n]+join


def desert_eagle():
    """Use the authored report and synthesize the matching holster and slide contacts."""
    arsenal = runpy.run_path(str(PROJECT / 'Tools/Arsenal/build_audio.py'))
    cue = arsenal['Cue']
    with wave.open(str(arsenal['OUT'] / 'S_DesertEagle.wav')) as f:
        assert f.getparams()[:3] == (1, 2, arsenal['RATE'])
        fire = f.readframes(f.getnframes())
    draw = cue('DesertEagleDraw', .31)
    draw.latch(.005, .44, 1.26)
    draw.layer(.016, .22, .047, .046, 612, 2607, .086, q=.8, pulse=43)
    draw.latch(.148, .28, .71)
    stow = cue('DesertEagleStow', .26)
    stow.layer(0, .29, .033, .042, 1683, 322, .083, q=.74)
    stow.layer(.09, .49, .004, .022, 213, 123)
    stow.latch(.117, .41, .69)
    stow.latch(.152, .21, 1.29)
    empty = cue('DesertEagleEmpty', .16)
    empty.latch(.002, .43, .81)
    empty.layer(.006, .15, .0003, .017, 3070, 1848, q=9)
    empty.latch(.029, .12, 1.16)
    reload = cue('DesertEagleReload', 1.15)
    # Magazine release, seating tap and slide rack align with FFarmReload::Sample.
    reload.layer(0, .08, .048, .063, 790, 275, q=.81)
    reload.latch(.207, .48, 1.21)
    reload.layer(.228, .16, .027, .057, 2038, 427, .087, q=1.32)
    reload.layer(.593, .18, .064, .042, 421, 1987, .085, q=1.09)
    reload.latch(.816, .78, .68)
    reload.layer(.822, .4, .001, .023, 227, 133)
    reload.layer(.926, .29, .017, .041, 1087, 2853, .06, q=1.12)
    reload.latch(.991, .47, 1.05)
    reload.latch(1.047, .72, .71)
    def upsample(pcm):
        return array('h', audioop.ratecv(pcm, 2, 1, arsenal['RATE'], RATE, None)[0])
    out = {'DesertEagleFire': upsample(fire)}
    for part in (draw, stow, empty, reload):
        part.reflections(.12)
        out[part.name] = upsample(array('h', (round(24000*math.tanh(x)) for x in part.samples)))
    return out


def assemble():
    out = {}
    # Start, steady RPM, acceleration and key-off ranges in the original field recordings.
    motors = {
        'Truck': ((.07, 2.75), ('Truck', 3.57, 9.6), (10.26, 13.12), (13.24, 16.18)),
        'Bike': ((.02, 2.92), ('BikeRun', 1.23, 4.52), (9.82, 13.18), (15.46, 16.4)),
        'Tank': ((8.40, 10.95), ('Tank', 28.55, 35.48), (19.83, 22.45), (35.58, 37.34)),
        'Vtol': ((.05, 2.89), ('VtolRun', .42, 6.12), (9.90, 13.74), (16., 16.57)),
        'Taxi': ((.19, 2.8), ('Taxi', 3.85, 9.48), (10.31, 13.4), (15.68, 16.55)),
        'Police': ((.03, 2.81), ('PoliceRun', .12, 3.2), (9.88, 12.97), (13.02, 15.45)),
        'Sedan': ((.01, 2.89), ('SedanRun', .3, 6.08), (10.36, 12.94), (15.69, 16.46)),
        'Bus': ((.83, 2.85), ('Bus', 3.73, 9.54), (10.27, 12.96), (12.96, 14.85)),
        'Van': ((.02, 2.83), ('Van', 4.03, 8.48), (10.23, 13.12), (1.65, 2.84))
    }
    for name, (start, bed, boost, stop) in motors.items():
        out[name+'Start'] = clip(name, *start)
        out[name+'Loop'] = loop(clip(*bed))
        out[name+'Boost'] = clip(name, *boost)
        tail = clip(name, *stop)
        if name not in ('Tank', 'Truck'):
            # Keep the corresponding engine behind the kill switch or brake release.
            duration = 1.55 if name == 'Vtol' else .84
            down = clip(bed[0], bed[1], bed[1]+duration, .94, slow=True)
            tail = layer((0, 1, down), (.32 if name == 'Bus' else .04, .54, tail))
        out[name+'Stop'] = tail
    out['MetalCrash'] = clip('Crash')
    # Keep acceleration grounded in the same drivetrain as its idle.
    for model, ratio in (('Taxi', .27), ('Sedan', .43), ('Van', .65)):
        path, head, _ = motors[model][1]
        rev = clip(path, head, head+2.26, 1.31, reverse=True, slow=True)
        rev.reverse()
        out[model+'Boost'] = layer((0, .95, rev), (.05, ratio, out[model+'Boost']))

    # Match the sounds to the handling window and action cadence of each weapon.
    c = clip
    out['KnifeDraw'] = c('Edges', .05, .85)
    out['KnifeStow'] = c('Edges', 1.52, 2.38, .89)
    out['KnifeFire'] = c('Edges', 3.12, 3.91)
    out['KnifeHit'] = layer((0, .9, c('Farm', 6.57, 6.96, .68)), (.01, .41, c('Edges', .14, .52, .72)))
    out['CarbineDraw'] = c('Carbine', .1, 1.25, 1.17)
    out['CarbineStow'] = layer((0, .47, c('Armory', 0, .61, .83)), (.14, .74, c('Carbine', 3.12, 3.73, .85)))
    out['CarbineFire'] = layer((0, 1, c('CarbineShot', 0, .78)), (.014, .39, c('CarbineShot', .01, .42, .72)),
                               (.039, .22, c('Carbine', 3.02, 3.59, 1.2)))
    out['CarbineReload'] = layer((0, .63, c('Carbine', 3.02, 3.53)), (.19, .32, c('Ammo', 0, 1, .75)),
                                 (.50, 1, c('Carbine', 5.14, 6.4, 1.05)))
    out['CarbineEmpty'] = c('Carbine', 7.26, 7.79)
    out.update(desert_eagle())
    out['RocketDraw'] = c('Rocket', .07, 1.48)
    out['RocketStow'] = c('Rocket', 1.93, 3.15)
    out['RocketFire'] = layer((0, 1, c('Rocket', 3.39, 5.54)), (.055, .43, c('Venting', .19, .64, .59, reverse=True)))
    out['RocketReload'] = layer((0, .82, c('Armory', 1.43, 2.4, .64)),
                                (.41, .5, c('Artillery', 9.51, 10.65, .92)),
                                (1.47, 1., c('Rocket', .07, .76, .94)))
    out['RocketEmpty'] = layer((0, .94, c('Armory', 1.46, 1.79, .75)), (.01, .32, c('Rocket', 8.62, 9.68, .72)))
    out['RocketBlast'] = layer((0, 1., c('Rocket', 9.94, 11.44, .82)), (.06, .52, c('Artillery', 0, 2.16, .76)))
    out['LaserDraw'] = c('Laser', .12, 1.2)
    out['LaserStow'] = c('Laser', 1.51, 2.69)
    out['LaserFire'] = layer((0, .43, c('BeamPulse', 0, .63, .91)), (.006, .94, c('Laser', 3.07, 3.45, .93)),
                             (.01, .37, c('Venting', .24, .65, 1.68, reverse=True)))
    out['LaserEmpty'] = layer((0, .74, c('Laser', 5.60, 6.08)), (.045, .85, c('Venting', .2, .66, .65, reverse=True)))
    out['LaserReload'] = layer((0, .75, c('Armory', 1.44, 2.18, .84)), (.12, .72, c('Laser', .48, 1.13, 1.28)))
    out['TankFire'] = c('Artillery', .01, 2.27, .91)
    out['VtolFire'] = layer((0, 1, c('Artillery', 2.62, 3.53, .88)), (.026, .32, c('Armory', 0, .61, 1.2)))
    out['TurretFire'] = layer((0, 1, c('Artillery', 4.37, 5.18, 1.28)), (.025, .38, c('Ammo', 0, 1, 1.13)))
    out['TurretBeam'] = layer((0, .93, c('Artillery', 5.84, 6.71)), (0, .57, c('BeamPulse', 0, .9, .69)))
    out['TurretMount'] = c('Artillery', 7.33, 9.2)
    out['TurretPack'] = c('Artillery', 9.39, 10.9)
    # Inventory and hands.
    out['PickWater'] = layer((0, .72, c('Gather', 0, 1.1)), (.02, .63, c('Pour', .19, .7, .84)))
    out['PickCrackers'] = c('Wrap', .12, .97, 1.34)
    out['PickApple'] = c('Gather', 2.47, 3.67, 1.13)
    out['PickBread'] = layer((0, .56, c('Wrap', .16, .9, .71)), (.12, .9, c('Food', 5, 5.78, .74)))
    out['PickRice'] = c('Gather', 5.12, 6.23)
    out['PickMedkit'] = c('Gather', 6.44, 7.63)
    # The lab supplies packets, loose kernels and heavier seed potatoes.
    out['SeedCarrot'] = layer((0, .54, c('Farm', 9.24, 10.23)), (.04, .61, c('Wrap', .36, .73, 1.14)))
    out['SeedCabbage'] = layer((0, .92, c('Wrap', .56, 1.29, .89)), (.24, .4, c('Farm', .12, .88, 1.34)))
    out['SeedPotato'] = layer((0, .45, c('Farm', 9.08, 9.81, .73)), (.13, 1, c('Food', 5.06, 5.72, .8)))
    out['SeedCorn'] = layer((0, .68, c('Wrap', .24, .72, .77)), (.15, .66, c('Gather', 5.39, 5.89, 1.32)))
    out['SeedBeet'] = layer((0, .86, c('Gather', 2.53, 2.95, .92)), (.12, .84, c('Farm', 9.47, 10.34, .97)))
    # Roots pull free of soil, leaves rustle, husks tear and a cob snaps off.
    out['PickCarrot'] = layer((0, .76, c('Farm', 9.14, 10.34, .78)), (.17, .78, c('Bite', .07, .31, .91)))
    out['PickCabbage'] = layer((0, .88, c('Wrap', .14, 1.29, .93)), (.09, .52, c('Farm', .13, .91, .74)))
    out['PickPotato'] = layer((0, .74, c('Food', 4.24, 4.86, .87)), (.27, 1, c('Gather', 2.96, 3.45, .71)))
    out['PickCorn'] = layer((0, .61, c('Wrap', .36, .95, .74)), (.23, .77, c('Food', .21, .82, .75)))
    out['PickBeet'] = layer((0, .56, c('Farm', .14, .92, .66)), (.26, .69, c('Gather', 2.47, 3.46, 1.04)))
    out['PackItem'] = layer((0, .83, c('Wrap', .18, .98, .81)), (.19, .75, c('Gather', 6.44, 6.88, .73)))
    out['PickScrap'] = c('Salvage', .02, 1.16, .75)
    out['PickTrophy'] = c('Salvage', 2.26, 3.05, .79)
    out['PickSample'] = c('Salvage', 3.07, 3.87)
    out['PickPaper'] = c('Wrap', .28, 1.24, .88, reverse=True)
    out['SeedRadio'] = layer((0, .50, c('Taxi', 1.91, 2.23, 1.44)), (.19, .54, c('Coins', 0, 1, .86)))
    out['PickRifle'] = c('Armory', .01, .98)
    out['PickLauncher'] = c('Armory', 1.39, 2.38)
    out['PickLaser'] = c('Armory', 3., 4.24)
    out['PickAmmo'] = layer((0, .62, c('Ammo')), (.09, .65, c('Salvage', .08, .61, 1.24)))
    out['PickRocket'] = c('Salvage', 7.63, 9.65, 1.27)
    out['EatCrackers'] = c('Cracker', 0, 1.88)
    out['EatApple'] = layer((0, .97, c('Bite')), (.52, .52, c('Cracker', 1.83, 2.69, .91)))
    out['EatBread'] = layer((0, .85, c('Food', 4.34, 4.9)), (.07, .78, c('Cracker', .78, 2.08, .87)))
    out['EatRice'] = layer((0, .56, c('Food', 6.17, 7.79)), (.41, .74, c('Cracker', 2.14, 3.47, .86)))
    out['DrinkWater'] = layer((0, .93, c('Food', 8.13, 9.79)), (.03, .59, c('Pour', .12, .87)))
    out['UseMedkit'] = c('Food', 10.37, 12.47)
    out['EatCarrot'] = layer((0, .83, c('Cracker', 0, .49, 1.16)), (.12, .69, c('Bite', .16, .5, 1.29)),
                             (.39, .64, c('Cracker', .56, 1.79, 1.11)))
    out['EatCabbage'] = layer((0, .58, c('Wrap', .14, .71, .83)), (.12, .92, c('Cracker', .86, 2.18, 1.04)))
    out['EatPotato'] = layer((0, .85, c('Bite', .17, .74, .71)), (.35, .48, c('Cracker', 1.22, 2.56, .8)))
    out['EatCorn'] = layer((0, .87, c('Cracker', .02, .26, 1.13)), (.19, .89, c('Cracker', .39, .69, 1.22)),
                           (.43, .72, c('Cracker', .14, .46, 1.07)), (.63, .58, c('Cracker', 2.02, 3.24)))
    out['EatBeet'] = layer((0, .68, c('Cracker', .18, .63, .85)), (.09, .92, c('Bite', .09, 1.17, .84)),
                           (.69, .49, c('Cracker', 2.59, 3.53, .89)))
    out['SowCarrot'] = c('Farm', .15, .92, .85)
    out['SowCabbage'] = layer((0, .69, c('Farm', 9.54, 10.24, 1.18)), (.2, .76, c('Farm', .26, .87, 1.08)))
    out['SowPotato'] = layer((0, .77, c('Food', 5.12, 5.78, .75)), (.19, .88, c('Farm', .15, .92, .69)))
    out['SowCorn'] = layer((0, .63, c('Gather', 2.47, 2.95, 1.28)), (.11, .8, c('Farm', 9.02, 10.31)))
    out['SowBeet'] = layer((0, .71, c('Farm', .15, .49, 1.12)), (.15, .8, c('Food', 4.37, 4.89, 1.04)))
    out['WaterCrop'] = layer((0, .91, c('Pour', .16, 2.25)), (.12, .52, c('Farm', 1.89, 3.18, .88)))
    out['WaterPump'] = layer((0, 1, c('Farm', 4., 5.74)), (.32, .83, c('Pour', 0, 1.52, .81)))
    out['UseWood'] = c('Farm', 6.5, 7.55)
    out['DrawerOpen'] = c('Cabinets', .1, 1.09)
    out['DrawerClose'] = c('Cabinets', 1.74, 2.69)
    out['CabinetOpen'] = c('Cabinets', 3.12, 4.47)
    out['CabinetClose'] = layer((0, .9, c('Cabinets', 8, 8.93, .72)), (.24, .6, c('Farm', 10.70, 11.07, .73)))
    out['LockerOpen'] = c('Cabinets', 6.16, 7.44)
    out['LockerClose'] = layer((0, .64, c('Cabinets', 8.01, 8.82)), (.22, .66, c('Edges', 5.09, 6.54, 1.24)))
    out['CrateOpen'] = c('Cabinets', 9.4, 11.33)
    out.update(player_sounds(clip, layer))
    return out

def main():
    GAME.mkdir(parents=True, exist_ok=True)
    PREVIEW.mkdir(exist_ok=True)
    pistol_only = '--desert-eagle' in sys.argv
    clips = desert_eagle() if pistol_only else assemble()
    expected = {key for key in BANK if not pistol_only or key.startswith('DesertEagle')}
    assert set(clips) == expected, set(clips) ^ expected
    seen = set()
    for name, samples in clips.items():
        steady = name.endswith('Loop')
        peak = audioop.max(samples, 2)
        rms = audioop.rms(samples, 2)
        assert rms > 0 and len(samples) > .045*RATE, name
        gain = min(26500/peak, (4600 if steady else 5300)/rms)
        s = array('h', audioop.mul(samples, 2, gain))
        if not steady:
            release = round(RATE*.42) if name == 'JetStart' else min(len(s)//5, 2380)
            for n, fade in ((1, 56), (-1, release)):
                for i in range(fade):
                    pos = i if n > 0 else -i-1
                    s[pos] = round(s[pos] * i / fade)
        key = hashlib.sha256(s).digest()
        if key in seen:
            raise ValueError('Duplicate recording for '+name)
        seen.add(key)
        clips[name] = s
        save(GAME / f'S_{name}.wav', s)
    if pistol_only:
        print(f'{len(seen)} unique Desert Eagle effects')
        return
    motors = BANK[:36] + ['MetalCrash', 'TankFire', 'VtolFire']
    hands = BANK[BANK.index('EatCrackers'):BANK.index('WalkHardA')]
    player = BANK[BANK.index('WalkHardA'):]
    arsenal = [k for k in BANK if k not in motors and k not in hands and k not in player]
    for reel, keys in [('Motors', motors), ('Arsenal', arsenal), ('Hands', hands), ('Player', player)]:
        output = array('h')
        for key in keys:
            part = clips[key]
            if key.endswith('Loop'):
                part = part[-RATE//2:] + part[:RATE//2]
                for i in range(1500):
                    part[i] = round(part[i] * i/1500)
                    part[-1-i] = round(part[-1-i] * i/1500)
            output.extend(part)
            output.extend(array('h', [0])*int(.19*RATE))
        save(PREVIEW / f'{reel}.wav', output)
    print(f'{len(seen)} unique effects, {sum(k.endswith("Loop") for k in BANK)} engine loops')


if __name__ == '__main__':
    main()
