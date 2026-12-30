; SPDX-FileCopyrightText: 2026 Dāvis (graavis)
; SPDX-License-Identifier: AGPL-3.0-only
; Kauns for Windows: the installer. Built by build.sh with NSIS.
Unicode true
!include MUI2.nsh
!include LogicLib.nsh
!include x64.nsh
!include WinVer.nsh
Name "Kauns"
OutFile "${OUT}"
RequestExecutionLevel admin
SetCompressor /SOLID lzma
BrandingText "Kauns ${VER}"
VIProductVersion "${VER}.0"
VIAddVersionKey "ProductName" "Kauns"
VIAddVersionKey "FileDescription" "Kauns installer"
VIAddVersionKey "FileVersion" "${VER}"
VIAddVersionKey "ProductVersion" "${VER}"
VIAddVersionKey "LegalCopyright" "2026 Dāvis (graavis), AGPL-3.0-only"
!ifdef NSIS_WIN32_MAKENSIS
  !define SEP "\"
!else
  !define SEP "/"     ; built on Linux or a Mac
!endif
!define KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\Kauns"
Var Target
Var Failed

!define MUI_ICON "kauns.ico"
!define MUI_UNICON "kauns.ico"
!define MUI_WELCOMEFINISHPAGE_BITMAP "side.bmp"
!define MUI_WELCOMEFINISHPAGE_BITMAP_STRETCH AspectFitHeight
!define MUI_WELCOMEPAGE_TITLE "Kauns ${VER}"
!define MUI_WELCOMEPAGE_TEXT "One knob and ten moods for vocals, as a 64-bit VST3 effect.$\r$\n$\r$\nClose your music app before you continue. If an earlier version is installed, this one replaces it.$\r$\n$\r$\nIt goes into the folder where music apps look for VST3 plug-ins:$\r$\nC:\Program Files\Common Files\VST3"
!define MUI_FINISHPAGE_TITLE "Kauns is installed"
!define MUI_FINISHPAGE_TEXT "Open your music app and look for Kauns among the VST3 effects. If it is not there, rescan plug-ins in the app's settings."
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

!macro FindTarget
  SetShellVarContext all
  SetRegView 64
  StrCpy $Target "$COMMONFILES64\VST3\Kauns.vst3"
!macroend

Function .onInit
  ${IfNot} ${RunningX64}
    MessageBox MB_ICONSTOP "Kauns needs 64-bit Windows." /SD IDOK
    Abort
  ${EndIf}
  ${IfNot} ${AtLeastWin10}
    MessageBox MB_ICONSTOP "Kauns needs Windows 10 or 11." /SD IDOK
    Abort
  ${EndIf}
  !insertmacro FindTarget
FunctionEnd
Function un.onInit
  !insertmacro FindTarget
FunctionEnd

; A plug-in that is loaded cannot be renamed, so this finds out before anything is changed.
!macro MoveAside un
Function ${un}MoveAside
  StrCpy $Failed 0
  again:
  ${If} ${FileExists} "$Target\Contents\x86_64-win\Kauns.vst3"
    ClearErrors
    Delete "$Target\Contents\x86_64-win\Kauns.vst3"
    ${If} ${Errors}
      MessageBox MB_RETRYCANCEL|MB_ICONEXCLAMATION "Kauns is in use. Close your music app, then try again." /SD IDCANCEL IDRETRY again
      StrCpy $Failed 1
      Return
    ${EndIf}
  ${EndIf}
  RMDir /r "$Target\Contents"
  RMDir "$Target"
FunctionEnd
!macroend
!insertmacro MoveAside ""
!insertmacro MoveAside "un."

Section
  Call MoveAside
  ${If} $Failed == 1
    SetErrorLevel 2
    Abort "Nothing was changed."
  ${EndIf}
  ClearErrors
  SetOutPath "$Target"
  File /r "${BUNDLE}${SEP}Contents"
  SetOutPath "$PROGRAMFILES64\Kauns"
  File "kauns.ico"
  WriteUninstaller "$PROGRAMFILES64\Kauns\Uninstall.exe"
  ${If} ${Errors}
    SetErrorLevel 2
    MessageBox MB_ICONSTOP "Some files could not be written. Kauns may not be complete, so please run this installer again." /SD IDOK
    Abort "Some files could not be written."
  ${EndIf}
  WriteRegStr HKLM "${KEY}" "DisplayName" "Kauns"
  WriteRegStr HKLM "${KEY}" "DisplayVersion" "${VER}"
  WriteRegStr HKLM "${KEY}" "DisplayIcon" "$PROGRAMFILES64\Kauns\kauns.ico"
  WriteRegStr HKLM "${KEY}" "UninstallString" '"$PROGRAMFILES64\Kauns\Uninstall.exe"'
  WriteRegDWORD HKLM "${KEY}" "EstimatedSize" ${SIZE}
  WriteRegDWORD HKLM "${KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${KEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  Call un.MoveAside
  ${If} $Failed == 1
    SetErrorLevel 2
    Abort "Nothing was removed."
  ${EndIf}
  SetOutPath "$TEMP"
  Delete "$PROGRAMFILES64\Kauns\kauns.ico"
  Delete "$PROGRAMFILES64\Kauns\Uninstall.exe"
  RMDir "$PROGRAMFILES64\Kauns"
  DeleteRegKey HKLM "${KEY}"
SectionEnd
