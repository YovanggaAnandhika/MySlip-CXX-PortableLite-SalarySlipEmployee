; Standard NSIS Modern UI 2 Installer for MySlip
!include "MUI2.nsh"
!include "x64.nsh"

!ifndef APP_TARGET
  !define APP_TARGET "myslip"
!endif
!ifndef APP_NAME
  !define APP_NAME "MySlip"
!endif
!ifndef APP_VERSION
  !define APP_VERSION "1.0.0"
!endif
!ifndef ORG_NAME
  !define ORG_NAME "DKA"
!endif
!ifndef CONTACT_EMAIL
  !define CONTACT_EMAIL "hrd@dka.co.id"
!endif
!ifndef STAGE_DIR
  !define STAGE_DIR "..\..\dist\windows\app"
!endif
!ifndef OUT_FILE
  !define OUT_FILE "..\..\dist\windows\${APP_NAME}-${APP_VERSION}-win64-setup.exe"
!endif
!ifndef EULA_FILE
  !define EULA_FILE "EULA.txt"
!endif
!ifndef ICON_FILE
  !define ICON_FILE "..\icons\app_logo.ico"
!endif

!define REG_UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP_NAME}"

Name "${APP_NAME} ${APP_VERSION}"
OutFile "${OUT_FILE}"
InstallDir "$PROGRAMFILES64\${APP_NAME}"
InstallDirRegKey HKLM "${REG_UNINST_KEY}" "InstallLocation"
RequestExecutionLevel admin
Unicode True
SetCompressor /SOLID /FINAL lzma
SetCompressorDictSize 64

; Standard NSIS Modern UI Settings
!define MUI_ABORTWARNING
!define MUI_ICON "${ICON_FILE}"
!define MUI_UNICON "${ICON_FILE}"

; Install Types (Standard NSIS Install / Reinstall / Repair)
InstType "Install / Reinstall"
InstType "Repair (Restore Application Files)"

; Standard NSIS Pages
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "${EULA_FILE}"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_TARGET}.exe"
!insertmacro MUI_PAGE_FINISH

; Standard NSIS Uninstaller Pages
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

!insertmacro MUI_LANGUAGE "English"

Function .onInit
  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}

  ; If already installed, pre-fill $INSTDIR from previous installation
  ReadRegStr $0 HKLM "${REG_UNINST_KEY}" "InstallLocation"
  ${If} $0 != ""
    StrCpy $INSTDIR "$0"
  ${EndIf}
FunctionEnd

Section "${APP_NAME} Application (Required)" SEC_CORE
  SectionIn 1 2 RO
  SetOverwrite on
  SetOutPath "$INSTDIR"

  ; Install all staged binaries, Qt6 plugins, and runtime DLLs
  File /r "${STAGE_DIR}\*.*"

  ; Create writable database directory next to myslip.exe and grant Users Modify (RW) ACL
  CreateDirectory "$INSTDIR\database"
  nsExec::ExecToLog 'icacls "$INSTDIR\database" /grant *S-1-5-32-545:(OI)(CI)M /T'

  ; Write uninstaller
  WriteUninstaller "$INSTDIR\Uninstall.exe"

  ; Register in Windows Add/Remove Programs
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayName" "${APP_NAME}"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayVersion" "${APP_VERSION}"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "Publisher" "${ORG_NAME}"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "Contact" "${CONTACT_EMAIL}"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "InstallLocation" "$INSTDIR"
  WriteRegStr HKLM "${REG_UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
  WriteRegStr HKLM "${REG_UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
  WriteRegStr HKLM "${REG_UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_TARGET}.exe"
  WriteRegDWORD HKLM "${REG_UNINST_KEY}" "NoModify" 1
  WriteRegDWORD HKLM "${REG_UNINST_KEY}" "NoRepair" 0
SectionEnd

Section "Start Menu & Desktop Shortcuts" SEC_SHORTCUTS
  SectionIn 1
  SetShellVarContext all
  CreateDirectory "$SMPROGRAMS\${APP_NAME}"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\${APP_NAME}.lnk" "$INSTDIR\${APP_TARGET}.exe"
  CreateShortcut "$SMPROGRAMS\${APP_NAME}\Uninstall ${APP_NAME}.lnk" "$INSTDIR\Uninstall.exe"
  CreateShortcut "$DESKTOP\${APP_NAME}.lnk" "$INSTDIR\${APP_TARGET}.exe"
SectionEnd

!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_CORE} "Core application executable, Qt6 runtime, and encrypted database/PDF libraries. Required for Install, Reinstall, and Repair."
  !insertmacro MUI_DESCRIPTION_TEXT ${SEC_SHORTCUTS} "Create Start Menu and Desktop shortcuts for ${APP_NAME}."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

Section "Uninstall"
  SetShellVarContext all
  Delete "$DESKTOP\${APP_NAME}.lnk"
  RMDir /r "$SMPROGRAMS\${APP_NAME}"

  RMDir /r "$INSTDIR"

  ${If} ${RunningX64}
    SetRegView 64
  ${EndIf}
  DeleteRegKey HKLM "${REG_UNINST_KEY}"
SectionEnd
