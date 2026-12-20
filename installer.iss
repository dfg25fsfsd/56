[Setup]
AppName=OpenWave
AppVersion=1.0.0
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
OutputDir=installer_out
OutputBaseFilename=OpenWave-Setup
Compression=lzma
SolidCompression=yes
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Uninstallable=yes
CreateUninstallRegKey=yes
UninstallFilesDir={commoncf64}\VST3\OpenWave-uninstall

[Files]
Source: "build\OpenWave_artefacts\Release\VST3\OpenWave.vst3\*"; DestDir: "{commoncf64}\VST3\OpenWave.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion
