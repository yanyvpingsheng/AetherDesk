# Offline wireless panel test

Run `build.cmd` here after building with the optional Android runtime. To use a separate trusted FFmpeg 7.0 build, set `AETHERDESK_TEST_FFMPEG` to the folder containing avutil-59.dll, avcodec-61.dll and swresample-5.dll.

This test intercepts child-process launches and uses a loopback mock server. It never opens the live phone configuration or calls ADB. Two synthetic frames check decoded pixel colors, display dimensions, orientation change and touch coordinates. The desktop tests simulate the controller independently.

The tiny test frames are generated from solid colors, with no recording or external input. You can regenerate them with FFmpeg and libx264.

```powershell
ffmpeg -nostdin -loglevel error -f lavfi -i color=c=red:s=480x768:r=1 -frames:v 1 -c:v libx264 -pix_fmt yuv420p -preset ultrafast -tune zerolatency -threads 1 -f h264 -y red.h264
ffmpeg -nostdin -loglevel error -f lavfi -i color=c=lime:s=960x432:r=1 -frames:v 1 -c:v libx264 -pix_fmt yuv420p -preset ultrafast -tune zerolatency -threads 1 -f h264 -y green.h264
```
