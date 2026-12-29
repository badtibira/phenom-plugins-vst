; makensis -DPLUGIN=<path to Phenom Chords.vst3 folder> -DOUT=<installer path> installer.nsi
!include "x64.nsh"
Target amd64-unicode
Name "Phenom Chords"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PhenomChords"

Section
  ${IfNot} ${RunningX64}
    MessageBox MB_OK "Phenom Chords needs 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
  ClearErrors
  SetOutPath "$COMMONFILES64\VST3\Phenom Chords.vst3"
  File /r "${PLUGIN}/*"
  ${If} ${Errors}
    MessageBox MB_OK "Phenom Chords could not be copied. Close FL Studio and run this again."
    Abort
  ${EndIf}
  CreateDirectory "$PROGRAMFILES64\Phenom Chords"
  SetOutPath "$PROGRAMFILES64\Phenom Chords"
  File "CREDITS.txt"
  File "LICENSE"
  WriteUninstaller "$PROGRAMFILES64\Phenom Chords\Uninstall.exe"
  WriteRegStr HKLM "${KEY}" "DisplayName" "Phenom Chords"
  WriteRegStr HKLM "${KEY}" "Publisher" "Phenom Technology"
  WriteRegStr HKLM "${KEY}" "DisplayVersion" "0.2.0"
  WriteRegStr HKLM "${KEY}" "UninstallString" '"$PROGRAMFILES64\Phenom Chords\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  SetRegView 64
  RMDir /r "$COMMONFILES64\VST3\Phenom Chords.vst3"
  Delete "$PROGRAMFILES64\Phenom Chords\Uninstall.exe"
  Delete "$PROGRAMFILES64\Phenom Chords\CREDITS.txt"
  Delete "$PROGRAMFILES64\Phenom Chords\LICENSE"
  RMDir "$PROGRAMFILES64\Phenom Chords"
  DeleteRegKey HKLM "${KEY}"
SectionEnd
