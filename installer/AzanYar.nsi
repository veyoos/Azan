; ---------------------------------------------------------------------------
;  اذان‌یار (AzanYar) installer
;  Persian (Farsi) UI, per-user install (no admin prompt), Start Menu + desktop
;  shortcuts, uninstaller.
;
;  build:  makensis -V2 installer/AzanYar.nsi
; ---------------------------------------------------------------------------
Unicode true
SetCompressor /SOLID lzma
SetCompressorDictSize 32

!define APP_DIR      "AzanYar"
!define APP_EXE      "AzanYar.exe"
!define APP_NAME_FA  "اذان‌یار"
!define APP_NAME_EN  "AzanYar"
!define APP_VER      "1.0.0"
!define APP_AUTHOR   "معین فرزان"
!define APP_PUB      "Moien Farzan"
!define APP_ID       "MoienFarzan.AzanYar"
!define SRC_DIR      "..\build\app"

Name "${APP_NAME_FA} ${APP_VER}"
OutFile "..\AzanYar-Setup.exe"
InstallDir "$LOCALAPPDATA\${APP_DIR}"
InstallDirRegKey HKCU "Software\${APP_ID}" "InstallDir"
RequestExecutionLevel user
BrandingText "${APP_NAME_FA} — ساخته شده توسط ${APP_AUTHOR}"
ShowInstDetails show
ShowUninstDetails show
XPStyle on
CRCCheck on

VIProductVersion "1.0.0.0"
VIAddVersionKey "ProductName"     "${APP_NAME_EN}"
VIAddVersionKey "FileDescription" "نصب برنامه اذان‌یار"
VIAddVersionKey "FileVersion"     "${APP_VER}"
VIAddVersionKey "ProductVersion"  "${APP_VER}"
VIAddVersionKey "LegalCopyright"  "© 2026 ${APP_PUB}"
VIAddVersionKey "CompanyName"     "${APP_PUB}"
VIAddVersionKey "Comments"        "Persian calendar, prayer times and contacts - author ${APP_PUB}"

!include "MUI2.nsh"
!include "FileFunc.nsh"

!define MUI_ICON   "app.ico"
!define MUI_UNICON "app.ico"
!define MUI_ABORTWARNING
!define MUI_HEADERIMAGE
!define MUI_HEADERIMAGE_RIGHT
!define MUI_WELCOMEFINISHPAGE_BITMAP "welcome.bmp"
!define MUI_UNWELCOMEFINISHPAGE_BITMAP "welcome.bmp"
!define MUI_HEADERIMAGE_BITMAP "header.bmp"

!define UNINST_KEY "Software\Microsoft\Windows\CurrentVersion\Uninstall\${APP_ID}"

; ---- pages -----------------------------------------------------------------
!insertmacro MUI_PAGE_WELCOME
!insertmacro MUI_PAGE_LICENSE "license-fa.txt"
!insertmacro MUI_PAGE_COMPONENTS
!insertmacro MUI_PAGE_DIRECTORY
!define MUI_STARTMENUPAGE_REGISTRY_ROOT "HKCU"
!define MUI_STARTMENUPAGE_REGISTRY_KEY "Software\${APP_ID}"
!define MUI_STARTMENUPAGE_REGISTRY_VALUENAME "StartMenuFolder"
Var StartMenuFolder
!insertmacro MUI_PAGE_STARTMENU Application $StartMenuFolder
!insertmacro MUI_PAGE_INSTFILES
!define MUI_FINISHPAGE_RUN "$INSTDIR\${APP_EXE}"
!define MUI_FINISHPAGE_RUN_TEXT "اجرای اذان‌یار"
!define MUI_FINISHPAGE_SHOWREADME "$INSTDIR\راهنما.txt"
!define MUI_FINISHPAGE_SHOWREADME_TEXT "نمایش راهنمای برنامه"
!insertmacro MUI_PAGE_FINISH

!insertmacro MUI_UNPAGE_WELCOME
!insertmacro MUI_UNPAGE_CONFIRM
!insertmacro MUI_UNPAGE_INSTFILES
!insertmacro MUI_UNPAGE_FINISH

; ---- language: the installer itself speaks Persian -------------------------
!insertmacro MUI_LANGUAGE "Farsi"

; ---------------------------------------------------------------------------
Section "برنامه اصلی اذان‌یار (الزامی)" SecMain
    SectionIn RO
    SetOutPath "$INSTDIR"
    SetOverwrite on

    File "${SRC_DIR}\${APP_EXE}"
    File "${SRC_DIR}\version.txt"
    File "${SRC_DIR}\راهنما.txt"

    ; assets: BYekan font + bundled azan files (the app also embeds them, this
    ; copy makes them replaceable by the user)
    SetOutPath "$INSTDIR\assets\azan"
    File "${SRC_DIR}\assets\azan\azan-sample-1.mp3"
    File "${SRC_DIR}\assets\azan\azan-sample-2.mp3"
    SetOutPath "$INSTDIR\assets\fonts"
    File "${SRC_DIR}\assets\fonts\BYekan-Azan.ttf"
    SetOutPath "$INSTDIR\assets"
    File "${SRC_DIR}\assets\icon.png"

    ; install the BYekan font for all users of this profile (best effort)
    SetOutPath "$INSTDIR"
    SetShellVarContext current
    CreateDirectory "$LOCALAPPDATA\Microsoft\Windows\Fonts"
    CopyFiles /SILENT "$INSTDIR\assets\fonts\BYekan-Azan.ttf" "$LOCALAPPDATA\Microsoft\Windows\Fonts"
    WriteRegStr HKCU "Software\Microsoft\Windows NT\CurrentVersion\Fonts" \
        "BYekan Azan (TrueType)" "$LOCALAPPDATA\Microsoft\Windows\Fonts\BYekan-Azan.ttf"

    WriteUninstaller "$INSTDIR\Uninstall.exe"

    ; ---- shortcuts -------------------------------------------------------
    !insertmacro MUI_STARTMENU_WRITE_BEGIN Application
        CreateDirectory "$SMPROGRAMS\$StartMenuFolder"
        CreateShortcut "$SMPROGRAMS\$StartMenuFolder\${APP_NAME_FA}.lnk" "$INSTDIR\${APP_EXE}"
        CreateShortcut "$SMPROGRAMS\$StartMenuFolder\حذف برنامه.lnk" "$INSTDIR\Uninstall.exe"
        !insertmacro MUI_STARTMENU_WRITE_END

    ; ---- registry --------------------------------------------------------
    WriteRegStr HKCU "Software\${APP_ID}" "InstallDir" "$INSTDIR"
    WriteRegStr HKCU "Software\${APP_ID}" "Version" "${APP_VER}"
    WriteRegStr HKCU "Software\${APP_ID}" "Author" "${APP_PUB}"

    WriteRegStr HKCU "${UNINST_KEY}" "DisplayName" "${APP_NAME_FA} (${APP_NAME_EN})"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayVersion" "${APP_VER}"
    WriteRegStr HKCU "${UNINST_KEY}" "Publisher" "${APP_PUB}"
    WriteRegStr HKCU "${UNINST_KEY}" "DisplayIcon" "$INSTDIR\${APP_EXE}"
    WriteRegStr HKCU "${UNINST_KEY}" "InstallLocation" "$INSTDIR"
    WriteRegStr HKCU "${UNINST_KEY}" "UninstallString" '"$INSTDIR\Uninstall.exe"'
    WriteRegStr HKCU "${UNINST_KEY}" "QuietUninstallString" '"$INSTDIR\Uninstall.exe" /S'
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoModify" 1
    WriteRegDWORD HKCU "${UNINST_KEY}" "NoRepair" 1
    ${GetSize} "$INSTDIR" "/S=0K" $0 $1 $2
    IntFmt $0 "0x%08X" $0
    WriteRegDWORD HKCU "${UNINST_KEY}" "EstimatedSize" "$0"

    ; optional autostart (the app has its own switch, this is a convenience)
    WriteRegStr HKCU "Software\${APP_ID}" "InstalledAt" "$INSTDIR"
    DetailPrint "اذان‌یار با موفقیت نصب شد."
SectionEnd

Section "میان‌بر روی دسکتاپ" SecDesktop
    CreateShortcut "$DESKTOP\${APP_NAME_FA}.lnk" "$INSTDIR\${APP_EXE}"
SectionEnd

Section "اجرای خودکار هنگام ورود به ویندوز" SecAutostart
    WriteRegStr HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "${APP_NAME_EN}" \
        '"$INSTDIR\${APP_EXE}" -tray'
SectionEnd

; section descriptions
!insertmacro MUI_FUNCTION_DESCRIPTION_BEGIN
    !insertmacro MUI_DESCRIPTION_TEXT ${SecMain} "فایل‌های برنامه، قلم BYekan و فایل‌های اذان."
    !insertmacro MUI_DESCRIPTION_TEXT ${SecDesktop} "ساخت میان‌بر اذان‌یار روی دسکتاپ."
    !insertmacro MUI_DESCRIPTION_TEXT ${SecAutostart} "اجرای برنامه در سینی سیستم با روشن شدن ویندوز (اختیاری)."
!insertmacro MUI_FUNCTION_DESCRIPTION_END

; ---------------------------------------------------------------------------
Section "Uninstall"
    ; stop a running instance so the files can be replaced / removed
    ExecWait 'taskkill /IM ${APP_EXE} /F'

    Delete "$INSTDIR\${APP_EXE}"
    Delete "$INSTDIR\version.txt"
    Delete "$INSTDIR\راهنما.txt"
    Delete "$INSTDIR\assets\azan\azan-sample-1.mp3"
    Delete "$INSTDIR\assets\azan\azan-sample-2.mp3"
    Delete "$INSTDIR\assets\fonts\BYekan-Azan.ttf"
    Delete "$INSTDIR\assets\icon.png"
    Delete "$INSTDIR\Uninstall.exe"

    RMDir "$INSTDIR\assets\azan"
    RMDir "$INSTDIR\assets\fonts"
    RMDir "$INSTDIR\assets"
    ; keep user data (settings + contacts) unless the folder is empty
    RMDir "$INSTDIR"

    ; fonts + registry + shortcuts
    SetShellVarContext current
    Delete "$LOCALAPPDATA\Microsoft\Windows\Fonts\BYekan-Azan.ttf"
    DeleteRegValue HKCU "Software\Microsoft\Windows NT\CurrentVersion\Fonts" "BYekan Azan (TrueType)"
    DeleteRegValue HKCU "Software\Microsoft\Windows\CurrentVersion\Run" "${APP_NAME_EN}"
    DeleteRegKey HKCU "Software\${APP_ID}"
    DeleteRegKey HKCU "${UNINST_KEY}"

    !insertmacro MUI_STARTMENU_GETFOLDER Application $StartMenuFolder
    Delete "$SMPROGRAMS\$StartMenuFolder\${APP_NAME_FA}.lnk"
    Delete "$SMPROGRAMS\$StartMenuFolder\حذف برنامه.lnk"
    RMDir "$SMPROGRAMS\$StartMenuFolder"
    Delete "$DESKTOP\${APP_NAME_FA}.lnk"
SectionEnd

Function .onInit
    ; detect a previous installation
    ReadRegStr $0 HKCU "Software\${APP_ID}" "InstallDir"
    StrCmp $0 "" done
    MessageBox MB_YESNO|MB_ICONQUESTION \
        "اذان‌یار قبلاً روی این سیستم نصب شده است. آیا می‌خواهید نسخه نصب‌شده به‌روزرسانی شود؟" \
        IDYES done
    Abort
    done:
FunctionEnd
