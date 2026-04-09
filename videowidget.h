#ifndef VIDEOWIDGET_H
#define VIDEOWIDGET_H

#include <QWidget>
#include <QLabel>
#include <QImage>
#include <QMutex>
#include <QThread>
#include <QTimer>
#include <QIODevice>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QAudioSink>
#include <QMediaDevices>
#else
#include <QAudioOutput>
#include <QAudioDeviceInfo>
#endif

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libavutil/imgutils.h>
#include <libswresample/swresample.h>
}

class VideoDecodeThread;

class VideoWidget : public QWidget
{
    Q_OBJECT

public:
    explicit VideoWidget(QWidget *parent = nullptr);
    ~VideoWidget();

    bool playStream(const QString &url);
    void stopStream();
    void setLabel(const QString &text);
    void enableAudio(bool enable);
    void setAudioEnabled(bool enable);
    bool isPlaying() const { return m_decodeThread != nullptr; }

public slots:
    void onFrameReady(const QImage &frame);
    void onTimerUpdate();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    QLabel *m_label;
    QString m_labelText;
    QImage m_currentFrame;
    QMutex m_mutex;
    VideoDecodeThread *m_decodeThread;
    bool m_audioEnabled;
    QTimer *m_updateTimer;
    bool m_hasNewFrame;
};

class VideoDecodeThread : public QThread
{
    Q_OBJECT

public:
    VideoDecodeThread(const QString &url, bool audioEnabled, QObject *parent = nullptr);
    ~VideoDecodeThread();

    void stop();
    void setAudioEnabled(bool enable);

signals:
    void frameReady(const QImage &frame);
    void error(const QString &msg);

protected:
    void run() override;

private:
    QString m_url;
    bool m_running;
    bool m_audioEnabled;

    // 视频相关
    AVFormatContext *m_formatCtx;
    AVCodecContext *m_videoCodecCtx;
    SwsContext *m_swsCtx;
    int m_videoStreamIndex;
    AVFrame *m_frame;
    AVFrame *m_rgbFrame;
    uint8_t *m_rgbBuffer;

    // 音频相关
    AVCodecContext *m_audioCodecCtx;
    SwrContext *m_swrCtx;
    int m_audioStreamIndex;
    AVFrame *m_audioFrame;
    uint8_t *m_audioBuffer;
    int m_audioBufferSize;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QAudioSink *m_audioSink;
#else
    QAudioOutput *m_audioOutput;
#endif
    QIODevice *m_audioDevice;

    void initAudio(int sampleRate, int channels);
    void playAudioFrame(AVFrame *frame);
};

#endif // VIDEOWIDGET_H
