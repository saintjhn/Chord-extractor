Unicode true
Target amd64-unicode
Name "Chord Extractor 0.7.0-beta.1"
OutFile "ChordExtractor-Setup-x64.exe"
RequestExecutionLevel admin
InstallDir "$COMMONFILES64\VST3"
Page directory
Page instfiles
Section
 ; This is a native x64 installer. Check presence without running third-party DLLs elevated.
 IfFileExists "$SYSDIR\VCRUNTIME140.dll" 0 missingVC
 IfFileExists "$SYSDIR\VCRUNTIME140_1.dll" 0 missingVC
 IfFileExists "$SYSDIR\MSVCP140.dll" 0 missingVC
 IfFileExists "$SYSDIR\MSVCP140_1.dll" vcReady missingVC
 missingVC:
 MessageBox MB_OKCANCEL|MB_ICONEXCLAMATION "AI requires Microsoft Visual C++ Redistributable x64. Install or repair it from https://aka.ms/vs/17/release/vc_redist.x64.exe and restart FL Studio. Click OK to continue with DSP available, or Cancel to stop installation." /SD IDOK IDOK vcReady
 Abort
 vcReady:
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\x86_64-win"
 File "dist\Chord Extractor.vst3\Contents\x86_64-win\Chord Extractor.vst3"
 File "dist\Chord Extractor.vst3\Contents\x86_64-win\onnxruntime.dll"
 File "dist\Chord Extractor.vst3\Contents\x86_64-win\onnxruntime_providers_shared.dll"
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\Resources"
 File "README.md"
 File "dist\InstallModel.exe"
 File "DIAGNOSTICO-IA.md"
 File "Tools\MIDI.html"
 SetOutPath "$INSTDIR\Chord Extractor.vst3\Contents\Resources\Licenses"
 File "Licenses\*.txt"
 SetOutPath "$INSTDIR\Chord Extractor FX.vst3\Contents\x86_64-win"
 File "dist\Chord Extractor FX.vst3\Contents\x86_64-win\Chord Extractor FX.vst3"
 File "dist\Chord Extractor FX.vst3\Contents\x86_64-win\onnxruntime.dll"
 File "dist\Chord Extractor FX.vst3\Contents\x86_64-win\onnxruntime_providers_shared.dll"
 SetOutPath "$INSTDIR\Chord Extractor FX.vst3\Contents\Resources"
 File "DIAGNOSTICO-IA.md"
 SetOutPath "$INSTDIR\Chord Extractor FX.vst3\Contents\Resources\Licenses"
 File "Licenses\*.txt"
SectionEnd
