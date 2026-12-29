; makensis -DPLUGIN=<path to Phenom Tables.vst3 folder> -DOUT=<installer path> installer.nsi
!include "x64.nsh"
Target amd64-unicode
Name "Phenom Tables"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PhenomTables"

Section
  ${IfNot} ${RunningX64}
    MessageBox MB_OK "Phenom Tables needs 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
  ; Version 0.1.0 was called Tidefold. It has the same plugin identity, so the two must not coexist.
  RMDir /r "$COMMONFILES64\VST3\Tidefold.vst3"
  Delete "$PROGRAMFILES64\Tidefold\Uninstall.exe"
  RMDir "$PROGRAMFILES64\Tidefold"
  DeleteRegKey HKLM "Software\Microsoft\Windows\CurrentVersion\Uninstall\Tidefold"
  ${If} ${FileExists} "$COMMONFILES64\VST3\Tidefold.vst3\*.*"
    MessageBox MB_OK "The earlier version is in use. Close FL Studio and run this again."
    Abort
  ${EndIf}
  ClearErrors
  SetOutPath "$COMMONFILES64\VST3\Phenom Tables.vst3"
  File /r "${PLUGIN}/*"
  ${If} ${Errors}
    MessageBox MB_OK "Phenom Tables could not be copied. Close FL Studio and run this again."
    Abort
  ${EndIf}
  CreateDirectory "$PROGRAMFILES64\Phenom Tables"
  WriteUninstaller "$PROGRAMFILES64\Phenom Tables\Uninstall.exe"
  WriteRegStr HKLM "${KEY}" "DisplayName" "Phenom Tables"
  WriteRegStr HKLM "${KEY}" "Publisher" "Phenom Technology"
  WriteRegStr HKLM "${KEY}" "DisplayVersion" "0.3.0"
  WriteRegStr HKLM "${KEY}" "UninstallString" '"$PROGRAMFILES64\Phenom Tables\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  SetRegView 64
  RMDir /r "$COMMONFILES64\VST3\Phenom Tables.vst3"
  Delete "$PROGRAMFILES64\Phenom Tables\Uninstall.exe"
  RMDir "$PROGRAMFILES64\Phenom Tables"
  DeleteRegKey HKLM "${KEY}"
SectionEnd
