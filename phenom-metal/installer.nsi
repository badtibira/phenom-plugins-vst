; makensis -DPLUGINS=<folder holding both .vst3 folders> -DOUT=<installer path> installer.nsi
!include "x64.nsh"
Target amd64-unicode
Name "Phenom Metal"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\PhenomMetal"

Section
  ${IfNot} ${RunningX64}
    MessageBox MB_OK "Phenom Metal needs 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
  ClearErrors
  SetOutPath "$COMMONFILES64\VST3\Phenom Metal.vst3"
  File /r "${PLUGINS}/Phenom Metal.vst3/*"
  SetOutPath "$COMMONFILES64\VST3\Phenom Metal Keys.vst3"
  File /r "${PLUGINS}/Phenom Metal Keys.vst3/*"
  ${If} ${Errors}
    MessageBox MB_OK "Phenom Metal could not be copied. Close FL Studio and run this again."
    Abort
  ${EndIf}
  CreateDirectory "$PROGRAMFILES64\Phenom Metal"
  SetOutPath "$PROGRAMFILES64\Phenom Metal"
  File "LICENSE"
  WriteUninstaller "$PROGRAMFILES64\Phenom Metal\Uninstall.exe"
  WriteRegStr HKLM "${KEY}" "DisplayName" "Phenom Metal"
  WriteRegStr HKLM "${KEY}" "Publisher" "Phenom Technology"
  WriteRegStr HKLM "${KEY}" "DisplayVersion" "0.2.0"
  WriteRegStr HKLM "${KEY}" "UninstallString" '"$PROGRAMFILES64\Phenom Metal\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  SetRegView 64
  RMDir /r "$COMMONFILES64\VST3\Phenom Metal.vst3"
  RMDir /r "$COMMONFILES64\VST3\Phenom Metal Keys.vst3"
  Delete "$PROGRAMFILES64\Phenom Metal\Uninstall.exe"
  Delete "$PROGRAMFILES64\Phenom Metal\LICENSE"
  RMDir "$PROGRAMFILES64\Phenom Metal"
  DeleteRegKey HKLM "${KEY}"
SectionEnd
