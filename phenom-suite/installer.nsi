; makensis -DPLUGINS=<folder holding all .vst3 folders> -DOUT=<installer path> -DVERSION=<version> installer.nsi
; Installs or updates every Phenom plugin at once.
!include "x64.nsh"
!include "FileFunc.nsh"
Target amd64-unicode
Name "Phenom Plugins"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
SetCompressorDictSize 96   ; the plugins share a lot, so a large window halves the size
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall"
!define VST "$COMMONFILES64\VST3"

!macro add NAME
  SetOutPath "${VST}\${NAME}.vst3"
  File /r "${PLUGINS}/${NAME}.vst3/*"
!macroend
; Puts the name in $0 when the installed plugin is open in a program.
!macro busy NAME
  ${If} ${FileExists} "${VST}\${NAME}.vst3\Contents\x86_64-win\${NAME}.vst3"
    ClearErrors
    FileOpen $1 "${VST}\${NAME}.vst3\Contents\x86_64-win\${NAME}.vst3" a
    ${If} ${Errors}
      StrCpy $0 "${NAME}"
    ${Else}
      FileClose $1
    ${EndIf}
  ${EndIf}
!macroend
; The single installers leave an entry of their own in Windows' app list. This one replaces them.
!macro forget NAME ID
  Delete "$PROGRAMFILES64\${NAME}\Uninstall.exe"
  Delete "$PROGRAMFILES64\${NAME}\LICENSE"
  Delete "$PROGRAMFILES64\${NAME}\CREDITS.txt"
  RMDir "$PROGRAMFILES64\${NAME}"
  DeleteRegKey HKLM "${UNKEY}\${ID}"
!macroend

Section
  ${IfNot} ${RunningX64}
    MessageBox MB_OK "The Phenom plugins need 64-bit Windows."
    Abort
  ${EndIf}
  SetRegView 64
  ; The first Phenom Tables was called Tidefold. It has the same plugin identity, so the two must not coexist.
  RMDir /r "${VST}\Tidefold.vst3"
  !insertmacro forget "Tidefold" "Tidefold"
  ; Check first that nothing is in use, so an update is never left half done.
  again:
  StrCpy $0 ""
  !insertmacro busy "Phenom Suite"
  !insertmacro busy "Phenom Suite FX"
  !insertmacro busy "Phenom Tables"
  !insertmacro busy "Phenom Layers"
  !insertmacro busy "Phenom Voice"
  !insertmacro busy "Phenom Chords"
  !insertmacro busy "Phenom Metal"
  !insertmacro busy "Phenom Metal Keys"
  ${If} $0 != ""
    MessageBox MB_RETRYCANCEL|MB_ICONINFORMATION "FL Studio is using $0. Save your song, close FL Studio, then click Retry." /SD IDCANCEL IDRETRY again
    SetErrorLevel 2
    Quit
  ${EndIf}
  ClearErrors
  !insertmacro add "Phenom Suite"
  !insertmacro add "Phenom Suite FX"
  !insertmacro add "Phenom Tables"
  !insertmacro add "Phenom Layers"
  !insertmacro add "Phenom Voice"
  !insertmacro add "Phenom Chords"
  !insertmacro add "Phenom Metal"
  !insertmacro add "Phenom Metal Keys"
  ${If} ${Errors}
    MessageBox MB_OK "Some plugins are in use and could not be updated. Close FL Studio and run this again."
    Abort
  ${EndIf}
  !insertmacro forget "Phenom Tables" "PhenomTables"
  !insertmacro forget "Phenom Layers" "PhenomLayers"
  !insertmacro forget "Phenom Voice" "PhenomVoice"
  !insertmacro forget "Phenom Chords" "PhenomChords"
  !insertmacro forget "Phenom Metal" "PhenomMetal"
  CreateDirectory "$PROGRAMFILES64\Phenom Plugins"
  SetOutPath "$PROGRAMFILES64\Phenom Plugins"
  File "LICENSE"
  File "CREDITS.txt"
  WriteUninstaller "$PROGRAMFILES64\Phenom Plugins\Uninstall.exe"
  WriteRegStr HKLM "${UNKEY}\PhenomPlugins" "DisplayName" "Phenom Plugins"
  WriteRegStr HKLM "${UNKEY}\PhenomPlugins" "Publisher" "Phenom Technology"
  WriteRegStr HKLM "${UNKEY}\PhenomPlugins" "DisplayVersion" "${VERSION}"
  ; Phenom Suite looks in this folder for newer versions. An update it downloaded itself runs from a temporary folder, so that one doesn't count.
  ${GetParameters} $2
  ClearErrors
  ${GetOptions} $2 "/UPDATE" $3
  ${If} ${Errors}
    WriteRegStr HKLM "${UNKEY}\PhenomPlugins" "Source" "$EXEDIR"
  ${EndIf}
  WriteRegStr HKLM "${UNKEY}\PhenomPlugins" "UninstallString" '"$PROGRAMFILES64\Phenom Plugins\Uninstall.exe"'
SectionEnd

Section "Uninstall"
  SetRegView 64
  RMDir /r "${VST}\Phenom Suite.vst3"
  RMDir /r "${VST}\Phenom Suite FX.vst3"
  RMDir /r "${VST}\Phenom Tables.vst3"
  RMDir /r "${VST}\Phenom Layers.vst3"
  RMDir /r "${VST}\Phenom Voice.vst3"
  RMDir /r "${VST}\Phenom Chords.vst3"
  RMDir /r "${VST}\Phenom Metal.vst3"
  RMDir /r "${VST}\Phenom Metal Keys.vst3"
  Delete "$PROGRAMFILES64\Phenom Plugins\Uninstall.exe"
  Delete "$PROGRAMFILES64\Phenom Plugins\LICENSE"
  Delete "$PROGRAMFILES64\Phenom Plugins\CREDITS.txt"
  RMDir "$PROGRAMFILES64\Phenom Plugins"
  DeleteRegKey HKLM "${UNKEY}\PhenomPlugins"
SectionEnd
