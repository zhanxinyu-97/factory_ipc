QT       += core gui widgets multimedia xml

TARGET = RtspDisplayServer
TEMPLATE = app

CONFIG += c++17 console

# FFmpeg 库配置
# FFmpeg 8 本地路径
FFMPEG_PATH = $$PWD/ffmpeg

INCLUDEPATH += $$FFMPEG_PATH/include

# 链接FFmpeg库 - 直接指定MinGW格式的库文件
LIBS += $$FFMPEG_PATH/lib/libavcodec.dll.a \
        $$FFMPEG_PATH/lib/libavformat.dll.a \
        $$FFMPEG_PATH/lib/libavutil.dll.a \
        $$FFMPEG_PATH/lib/libswscale.dll.a \
        $$FFMPEG_PATH/lib/libswresample.dll.a \
        $$FFMPEG_PATH/lib/libavdevice.dll.a \
        $$FFMPEG_PATH/lib/libavfilter.dll.a

# OpenSSL 库配置
OPENSSL_PATH = $$PWD/openssl

INCLUDEPATH += $$OPENSSL_PATH/include

# 链接OpenSSL库
LIBS += $$OPENSSL_PATH/lib/libssl-3-x64.dll $$OPENSSL_PATH/lib/libcrypto-3-x64.dll

# 运行时复制OpenSSL DLL到输出目录
win32 {
    QMAKE_POST_LINK += $$quote(cmd /c copy /y $$OPENSSL_PATH\\lib\\libssl-3-x64.dll $$OUT_PWD\\$$DESTDIR\\ 2>nul)
    QMAKE_POST_LINK += $$quote(&& cmd /c copy /y $$OPENSSL_PATH\\lib\\libcrypto-3-x64.dll $$OUT_PWD\\$$DESTDIR\\ 2>nul)
}

SOURCES += \
    main.cpp \
    mainwindow.cpp \
    videowidget.cpp \
    rtspscanner.cpp \
    deviceserver.cpp \
    devicemanager.cpp

HEADERS += \
    mainwindow.h \
    videowidget.h \
    rtspscanner.h \
    deviceserver.h \
    devicemanager.h

# 构建后复制DLL到输出目录
win32 {
    QMAKE_POST_LINK += $$quote(cmd /c copy /y $$FFMPEG_PATH\\bin\\*.dll $$OUT_PWD\\$$DESTDIR\\ 2>nul)
}
