; makensis -DPLUGIN=<path to Phenom Voice.vst3 folder> -DOUT=<installer path> installer.nsi
!include "x64.nsh"
Target amd64-unicode
Name "Phenom Voice"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PhenomVoice"

Section
  ${IfNot} ${RunningX64}
    MessageBox MB_OK "Phenom Voice needs 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
  ClearErrors
  SetOutPath "$COMMONFILES64\VST3\Phenom Voice.vst3"
  File /r "${PLUGIN}/*"
  ${If} ${Errors}
    MessageBox MB_OK "Phenom Voice could not be copied. Close FL Studio and run this again."
    Abort
  ${EndIf}
  CreateDirectory "$PROGRAMFILES64\Phenom Voice"
  SetOutPath "$PROGRAMFILES64\Phenom Voice"
  File "LICENSE"
  WriteUninstaller "$PROGRAMFILES64\Phenom Voice\Uninstall.exe"
  WriteRegStr HKLM "${KEY}" "DisplayName" "Phenom Voice"
  WriteRegStr HKLM "${KEY}" "Publisher" "Phenom Technology"
  WriteRegStr HKLM "${KEY}" "DisplayVersion" "0.2.0"
  WriteRegStr HKLM "${KEY}" "UninstallString" '"$PROGRAMFILES64\Phenom Voice\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  SetRegView 64
  RMDir /r "$COMMONFILES64\VST3\Phenom Voice.vst3"
  Delete "$PROGRAMFILES64\Phenom Voice\Uninstall.exe"
  Delete "$PROGRAMFILES64\Phenom Voice\LICENSE"
  RMDir "$PROGRAMFILES64\Phenom Voice"
  DeleteRegKey HKLM "${KEY}"
SectionEnd
