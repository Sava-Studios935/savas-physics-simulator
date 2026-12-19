; Sava's Physics Simulator - installer (per-user, no admin rights needed)
Unicode true
!define APPNAME "Sava's Physics Simulator"
!define EXE "SavasPhysicsSimulator.exe"
!define VERSION "1.0.0"
!define UNKEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\SavasPhysicsSimulator"

Name "${APPNAME}"
OutFile "SavasPhysicsSimulator-Setup.exe"
InstallDir "$LOCALAPPDATA\Programs\Sava's Physics Simulator"
InstallDirRegKey HKCU "Software\SavasPhysicsSimulator" "InstallDir"
RequestExecutionLevel user
SetCompressor /SOLID lzma
Icon "..\assets\icon\app.ico"
UninstallIcon "..\assets\icon\app.ico"
BrandingText "${APPNAME} ${VERSION}"
VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName" "${APPNAME}"
VIAddVersionKey "FileDescription" "${APPNAME} installer"
VIAddVersionKey "FileVersion" "1.0.0.0"
VIAddVersionKey "ProductVersion" "${VERSION}"
VIAddVersionKey "LegalCopyright" "Sava's Physics Simulator"
VIAddVersionKey "OriginalFilename" "SavasPhysicsSimulator-Setup.exe"

!include "MUI2.nsh"
!include "nsDialogs.nsh"
!include "LogicLib.nsh"

!define MUI_ICON "..\assets\icon\app.ico"
!define MUI_UNICON "..\assets\icon\app.ico"
!define MUI_ABORTWARNING
!define MUI_FINISHPAGE_RUN "$INSTDIR\${EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "Start ${APPNAME}"

Var LangCombo
Var LangIndex
Var DesktopCheck
Var DesktopIcon

!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_DIRECTORY
Page custom OptionsPage OptionsLeave
!insertmacro MUI_PAGE_INSTFILES
!insertmacro MUI_PAGE_FINISH
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_LANGUAGE "English"

Function OptionsPage
  !insertmacro MUI_HEADER_TEXT "Language / Jezik / Idioma / Langue / Sprache" "Choose the language of the program (you can change it later in Settings)."
  nsDialogs::Create 1018
  Pop $0
  ${NSD_CreateLabel} 0 0 100% 12u "Program language / Jezik programa / Idioma / Langue / Sprache"
  Pop $0
  ${NSD_CreateDropList} 0 16u 70% 80u ""
  Pop $LangCombo
  ${NSD_CB_AddString} $LangCombo "English"
  ${NSD_CB_AddString} $LangCombo "Srpski (latinica)"
  ${NSD_CB_AddString} $LangCombo "Српски (ћирилица)"
  ${NSD_CB_AddString} $LangCombo "Español"
  ${NSD_CB_AddString} $LangCombo "Français"
  ${NSD_CB_AddString} $LangCombo "Deutsch"
  ${NSD_CB_SelectString} $LangCombo "English"
  ${NSD_CreateCheckBox} 0 50u 100% 12u "Create a desktop shortcut"
  Pop $DesktopCheck
  ${NSD_Check} $DesktopCheck
  nsDialogs::Show
FunctionEnd

Function OptionsLeave
  SendMessage $LangCombo ${CB_GETCURSEL} 0 0 $LangIndex
  ${NSD_GetState} $DesktopCheck $DesktopIcon
FunctionEnd

Section "Install"
  SetOutPath "$INSTDIR"
  File "..\build-win\${EXE}"
  File "..\dist\README.txt"
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ; program language (the app reads settings.ini on start)
  CreateDirectory "$APPDATA\SavasPhysicsSimulator"
  FileOpen $0 "$APPDATA\SavasPhysicsSimulator\settings.ini" w
  FileWrite $0 "language=$LangIndex$\r$\nwindowed=0$\r$\nautosave=1$\r$\nconfirmExit=1$\r$\nuiScale=1$\r$\n"
  FileClose $0

  ; shortcuts
  CreateDirectory "$SMPROGRAMS\${APPNAME}"
  CreateShortCut "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk" "$INSTDIR\${EXE}" "" "$INSTDIR\${EXE}" 0
  CreateShortCut "$SMPROGRAMS\${APPNAME}\Uninstall.lnk" "$INSTDIR\Uninstall.exe"
  ${If} $DesktopIcon == ${BST_CHECKED}
    CreateShortCut "$DESKTOP\${APPNAME}.lnk" "$INSTDIR\${EXE}" "" "$INSTDIR\${EXE}" 0
  ${EndIf}

  ; .sps file association (current user)
  WriteRegStr HKCU "Software\Classes\.sps" "" "SavasPhysicsSimulator.Scene"
  WriteRegStr HKCU "Software\Classes\SavasPhysicsSimulator.Scene" "" "Sava's Physics Simulator scene"
  WriteRegStr HKCU "Software\Classes\SavasPhysicsSimulator.Scene\DefaultIcon" "" "$INSTDIR\${EXE},0"
  WriteRegStr HKCU "Software\Classes\SavasPhysicsSimulator.Scene\shell\open\command" "" '"$INSTDIR\${EXE}" "%1"'
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'

  WriteRegStr HKCU "Software\SavasPhysicsSimulator" "InstallDir" "$INSTDIR"
  WriteRegStr HKCU "${UNKEY}" "DisplayName" "${APPNAME}"
  WriteRegStr HKCU "${UNKEY}" "DisplayVersion" "${VERSION}"
  WriteRegStr HKCU "${UNKEY}" "DisplayIcon" "$INSTDIR\${EXE}"
  WriteRegStr HKCU "${UNKEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKCU "${UNKEY}" "Publisher" "Sava"
  WriteRegDWORD HKCU "${UNKEY}" "NoModify" 1
  WriteRegDWORD HKCU "${UNKEY}" "NoRepair" 1
SectionEnd

Section "Uninstall"
  Delete "$INSTDIR\${EXE}"
  Delete "$INSTDIR\README.txt"
  Delete "$INSTDIR\Uninstall.exe"
  RMDir "$INSTDIR"
  Delete "$SMPROGRAMS\${APPNAME}\${APPNAME}.lnk"
  Delete "$SMPROGRAMS\${APPNAME}\Uninstall.lnk"
  RMDir "$SMPROGRAMS\${APPNAME}"
  Delete "$DESKTOP\${APPNAME}.lnk"
  DeleteRegKey HKCU "Software\Classes\.sps"
  DeleteRegKey HKCU "Software\Classes\SavasPhysicsSimulator.Scene"
  DeleteRegKey HKCU "Software\SavasPhysicsSimulator"
  DeleteRegKey HKCU "${UNKEY}"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
  ; user data in %APPDATA%\SavasPhysicsSimulator (settings, autosave) is left on purpose
SectionEnd
