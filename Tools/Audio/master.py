"""Prepare the original stereo takes for UE and local listening. Requires FFmpeg."""
from pathlib import Path
import json
import os
import subprocess
import wave
from array import array

ROOT = Path(__file__).resolve().parents[2] / 'Saved' / 'AshAudio'
GAME, DEMO = ROOT / 'Game', ROOT / 'Preview'
FF = os.environ.get('FFMPEG', 'ffmpeg')
SCORES = ('BasinScore', 'CityScore')
CALLS = [f + e for f in ('Infected', 'Beast', 'Colossus') for e in ('Alert', 'Roar', 'Death')]


def run(*args):
    job = subprocess.run([FF, '-nostdin', '-hide_banner', '-nostats', '-y', *args],
                         stderr=subprocess.PIPE, encoding='utf-8', errors='replace')
    if job.returncode:
        raise RuntimeError(job.stderr)
    return job.stderr


def measure(path):
    report = run('-i', path, '-af', 'loudnorm=I=-19:LRA=10:TP=-2:print_format=json', '-f', 'null', '-')
    info = json.loads(report[report.rindex('{'):report.rindex('}')+1])
    return {k: float(info[k]) for k in ('input_i', 'input_tp')}


def score(source, output):
    # Wrap the final four seconds around the opening. The file boundary then
    # joins adjacent samples at t=4 instead of two unrelated room tones.
    norm = 'highpass=f=29,loudnorm=I=-19:LRA=10:TP=-2,aresample=48000'
    with wave.open(str(source)) as w:
        end = w.getnframes()/w.getframerate() - 4.
    filters = (f'{norm},asplit=3[a][b][c];'
               '[a]atrim=end=4,asetpts=PTS-STARTPTS[first];'
               f'[b]atrim=start=4:end={end},asetpts=PTS-STARTPTS[body];'
               f'[c]atrim=start={end},asetpts=PTS-STARTPTS[last];'
               '[last][first]acrossfade=d=4:c1=qsin:c2=qsin[join];'
               '[body][join]concat=n=2:v=0:a=1')
    run('-i', source, '-filter_complex', filters, '-ar', '48000', '-ac', '2', '-c:a', 'pcm_f32le', output)


def voice(source, output):
    with wave.open(str(source)) as w:
        step = w.getframerate()//100
        rms = []
        while block := w.readframes(step):
            samples = array('h', block)
            rms.append((sum(s*s for s in samples)/len(samples))**.5)
    cutoff = max(rms)*.015
    sound = [i for i, x in enumerate(rms) if x>cutoff]
    start = max(0, sound[0]-3)*.01
    end = min(len(rms), sound[-1]+11)*.01
    chain = (f'atrim=start={start}:end={end},asetpts=PTS-STARTPTS,'
             'aformat=channel_layouts=mono,highpass=f=47,afade=t=in:d=0.006,'
             f'afade=t=out:st={end-start-.07}:d=0.07')
    run('-i', source, '-af', chain, '-ar', '48000', '-ac', '1', '-c:a', 'pcm_f32le', output)


def process():
    for folder in (DEMO, GAME):
        folder.mkdir(parents=True, exist_ok=True)
    for name in [*SCORES, *CALLS]:
        path = GAME / ('S_'+name+'.wav')
        stage = ROOT / 'mixdown.wav'
        (score if name in SCORES else voice)(ROOT / (name+'.wav'), stage)
        stats = measure(stage)
        gain = min((-19 if name in SCORES else -16)-stats['input_i'], -2-stats['input_tp'])
        run('-i', stage, '-af', f'volume={gain}dB', '-c:a', 'pcm_s16le', path)
        stats = measure(path)
        with wave.open(str(path)) as w:
            print(name, w.getnframes()/w.getframerate(), stats['input_i'], stats['input_tp'])
        if stats['input_tp'] > -.5 or stats['input_i'] < -25:
            raise ValueError(f'Check levels of {name}')
    files = [arg for name in CALLS for arg in ('-i', GAME / ('S_'+name+'.wav'))]
    pads = ''.join(f'[{i}:a]apad=pad_dur=0.48[v{i}];' for i in range(len(CALLS)))
    pads += ''.join(f'[v{i}]' for i in range(len(CALLS)))+f'concat=n={len(CALLS)}:v=0:a=1'
    run(*files, '-filter_complex', pads, DEMO / 'MonsterCalls.wav')
    for name in [*SCORES, 'MonsterCalls']:
        path = GAME / ('S_'+name+'.wav') if name in SCORES else DEMO / (name+'.wav')
        run('-i', path, '-c:a', 'libmp3lame', '-b:a', '192k', DEMO / (name+'.mp3'))


if __name__ == '__main__':
    process()
