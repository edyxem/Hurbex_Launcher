hurbex_module(hurbex_adapter_windows
    SOURCES WindowsSystem.cpp AppPaths.cpp SingleInstance.cpp ProcessWatcher.cpp ForegroundWatcher.cpp TrayIcon.cpp ProcessStats.cpp FolderWatcher.cpp StartupEntries.cpp FilePicker.cpp EcdsaSignatureCheck.cpp Sha256.cpp DpapiSecretStore.cpp
    DEPS hurbex_core
    PRIVATE_DEPS shell32 ole32 advapi32 user32 bcrypt wintrust crypt32)
