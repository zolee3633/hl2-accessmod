from pathlib import Path
root = Path(__file__).resolve().parents[1]
iss = (root / 'installer/accessmod.iss').read_text(encoding='utf-8')
# 0.12.1: no restartreplace, no forced close -> no mixed DLL set
files_section = iss.split('[Files]')[1].split('[Icons]')[0]
assert 'Flags: ignoreversion restartreplace' not in files_section
assert 'CloseApplications=no' in iss
assert 'LockedFilesMessage' in iss
assert 'CleanArchivedAudioConvars' in iss
assert 'AudioLinesRemoved := CleanArchivedAudioConvars' in iss
assert '0.12.1' in iss
boot = (root / 'src/accessmod/shared/accessmod_bootstrap.h').read_text(encoding='utf-8')
assert 'Bootstrap DLL-keszlet' in boot
assert 'GetCurrentProcessId' in boot
print('installer safety ok')
