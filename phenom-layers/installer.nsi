; makensis -DPLUGIN=<path to Phenom Layers.vst3 folder> -DOUT=<installer path> installer.nsi
!include "x64.nsh"
Target amd64-unicode
Name "Phenom Layers"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PhenomLayers"

Section
  ${IfNot} ${RunningX64}
    MessageBox MB_OK "Phenom Layers needs 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
  ClearErrors
  SetOutPath "$COMMONFILES64\VST3\Phenom Layers.vst3"
  File /r "${PLUGIN}/*"
  ${If} ${Errors}
    MessageBox MB_OK "Phenom Layers could not be copied. Close FL Studio and run this again."
    Abort
  ${EndIf}
  CreateDirectory "$PROGRAMFILES64\Phenom Layers"
  SetOutPath "$PROGRAMFILES64\Phenom Layers"
  File "CREDITS.txt"
  File "LICENSE"
  WriteUninstaller "$PROGRAMFILES64\Phenom Layers\Uninstall.exe"
  WriteRegStr HKLM "${KEY}" "DisplayName" "Phenom Layers"
  WriteRegStr HKLM "${KEY}" "Publisher" "Phenom Technology"
  WriteRegStr HKLM "${KEY}" "DisplayVersion" "0.2.0"
  WriteRegStr HKLM "${KEY}" "UninstallString" '"$PROGRAMFILES64\Phenom Layers\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  SetRegView 64
  RMDir /r "$COMMONFILES64\VST3\Phenom Layers.vst3"
  Delete "$PROGRAMFILES64\Phenom Layers\Uninstall.exe"
  Delete "$PROGRAMFILES64\Phenom Layers\CREDITS.txt"
  Delete "$PROGRAMFILES64\Phenom Layers\LICENSE"
  RMDir "$PROGRAMFILES64\Phenom Layers"
  DeleteRegKey HKLM "${KEY}"
SectionEnd
