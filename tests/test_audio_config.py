from pathlib import Path
root = Path(__file__).resolve().parents[1]
cfg = (root / 'mod/cfg/accessmod_audio.cfg').read_text(encoding='utf-8')
required = {
    'cl_forcepreload 1',
    'sv_forcepreload 1',
    'snd_async_fullyasync 0',
    'snd_async_minsize 262144',
    'snd_mixahead 0.1',
    'snd_mix_async 1',
    'snd_noextraupdate 0',
    'snd_pitchquality 1',
}
lines = {line.strip() for line in cfg.splitlines() if line.strip() and not line.strip().startswith('//')}
assert required <= lines, required - lines
client = (root / 'src/accessmod/client/accessmod_client.cpp').read_text(encoding='utf-8')
assert client.index('exec accessmod_audio.cfg') < client.index('exec accessmod.cfg')
print('audio config ok')
