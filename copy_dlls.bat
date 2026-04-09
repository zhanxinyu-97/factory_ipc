@echo off
echo Copying FFmpeg DLL files to output directories...
copy /y ffmpeg\bin\*.dll debug\
copy /y ffmpeg\bin\*.dll release\
echo DLL files copied successfully
pause
