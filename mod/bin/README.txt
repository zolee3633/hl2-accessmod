Ebbe a mappába a build (CI vagy helyi build) teszi a binárisokat:

  client.dll                    - AccessMod kliens (Source SDK 2013 episodic)
  server.dll                    - AccessMod szerver (Source SDK 2013 episodic)
  Tolk.dll                      - képernyőolvasó-absztrakció (LGPLv3)
  nvdaControllerClient32.dll    - NVDA klienskönyvtár (LGPL-2.1)
  SAAPI32.dll                   - Tolk klienskönyvtár
  dolapi32.dll                  - Tolk klienskönyvtár
  LICENSE-Tolk.txt              - Tolk licencszövege
  LICENSE-NVDA.txt              - NVDA kliens licencszövege

A forráscsomagban ez a mappa szándékosan üres: játékfájlokat és
előre fordított DLL-eket nem terjesztünk forrásból. A telepíthető
csomagot a GitHub Actions workflow vagy a ci/build-windows.ps1 állítja elő.
