# Plays the intro video (Media Foundation, part of Windows: nothing to ship).
hurbex_module(hurbex_adapter_video SOURCES MfVideoPlayer.cpp DEPS hurbex_core PRIVATE_DEPS mfplat mfuuid windowscodecs ole32 oleaut32)
