#include "videowidget.h"
#include <QVBoxLayout>
#include <QPainter>
#include <QDebug>
#include <QAudioFormat>

// ==================== VideoWidget ====================

VideoWidget::VideoWidget(QWidget *parent)
    : QWidget(parent)
    , m_label(new QLabel(this))
    , m_decodeThread(nullptr)
    , m_audioEnabled(false)
    , m_updateTimer(new QTimer(this))
    , m_hasNewFrame(false)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_label);

    m_label->setAlignment(Qt::AlignCenter);
    m_label->setStyleSheet("background-color: black; color: white; font-size: 14px;");
    m_label->setText("No Signal");

    // 定时器控制帧更新频率，避免UI阻塞
    connect(m_updateTimer, &QTimer::timeout, this, &VideoWidget::onTimerUpdate);
    m_updateTimer->start(33);  // 约30fps
}

VideoWidget::~VideoWidget()
{
    stopStream();
}

bool VideoWidget::playStream(const QString &url)
{
    stopStream();

    m_decodeThread = new VideoDecodeThread(url, m_audioEnabled, this);
    connect(m_decodeThread, &VideoDecodeThread::frameReady,
            this, &VideoWidget::onFrameReady, Qt::QueuedConnection);
    connect(m_decodeThread, &VideoDecodeThread::error,
            [](const QString &msg) {
                qWarning() << "Video decode error:" << msg;
            });

    m_decodeThread->start();
    m_label->setText("Loading: " + url);
    return true;
}

void VideoWidget::stopStream()
{
    if (m_decodeThread) {
        m_decodeThread->stop();
        m_decodeThread->wait(1000);  // 最多等待1秒
        if (m_decodeThread->isRunning()) {
            m_decodeThread->terminate();  // 强制终止
            m_decodeThread->wait();
        }
        delete m_decodeThread;
        m_decodeThread = nullptr;
    }
    m_currentFrame = QImage();
    m_hasNewFrame = false;
    m_label->setText("No Signal");
}

void VideoWidget::setLabel(const QString &text)
{
    m_labelText = text;
    if (!m_decodeThread) {
        m_label->setText(text);
    }
}

void VideoWidget::enableAudio(bool enable)
{
    m_audioEnabled = enable;
}

void VideoWidget::setAudioEnabled(bool enable)
{
    m_audioEnabled = enable;
    // 如果正在播放，通知解码线程更新音频状态
    if (m_decodeThread) {
        m_decodeThread->setAudioEnabled(enable);
    }
}

void VideoWidget::onFrameReady(const QImage &frame)
{
    // 只保存最新帧，不立即更新UI
    m_mutex.lock();
    m_currentFrame = frame;
    m_hasNewFrame = true;
    m_mutex.unlock();
}

void VideoWidget::onTimerUpdate()
{
    if (m_hasNewFrame) {
        m_mutex.lock();
        QImage frame = m_currentFrame;
        m_hasNewFrame = false;
        m_mutex.unlock();

        // 在定时器中更新UI，避免阻塞
        QPixmap pixmap = QPixmap::fromImage(frame.scaled(
            m_label->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        m_label->setPixmap(pixmap);
    }
}

void VideoWidget::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);
}

void VideoWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (!m_currentFrame.isNull()) {
        QPixmap pixmap = QPixmap::fromImage(m_currentFrame.scaled(
            m_label->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
        m_label->setPixmap(pixmap);
    }
}

// ==================== VideoDecodeThread ====================

VideoDecodeThread::VideoDecodeThread(const QString &url, bool audioEnabled, QObject *parent)
    : QThread(parent)
    , m_url(url)
    , m_running(false)
    , m_audioEnabled(audioEnabled)
    , m_formatCtx(nullptr)
    , m_videoCodecCtx(nullptr)
    , m_swsCtx(nullptr)
    , m_videoStreamIndex(-1)
    , m_frame(nullptr)
    , m_rgbFrame(nullptr)
    , m_rgbBuffer(nullptr)
    , m_audioCodecCtx(nullptr)
    , m_swrCtx(nullptr)
    , m_audioStreamIndex(-1)
    , m_audioFrame(nullptr)
    , m_audioBuffer(nullptr)
    , m_audioBufferSize(0)
    , m_audioSink(nullptr)
    , m_audioDevice(nullptr)
{
}

VideoDecodeThread::~VideoDecodeThread()
{
    stop();
}

void VideoDecodeThread::stop()
{
    m_running = false;
}

void VideoDecodeThread::setAudioEnabled(bool enable)
{
    m_audioEnabled = enable;
    if (enable && m_audioCodecCtx && m_swrCtx && m_audioStreamIndex != -1) {
        // 重新启用音频，重新启动音频输出
        if (!m_audioDevice) {
            initAudio(m_audioCodecCtx->sample_rate, 2);
        }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        if (m_audioSink && m_audioSink->state() == QAudio::StoppedState) {
            m_audioDevice = m_audioSink->start();
        }
#else
        if (m_audioOutput && m_audioOutput->state() == QAudio::StoppedState) {
            m_audioDevice = m_audioOutput->start();
        }
#endif
    } else if (!enable && m_audioDevice) {
        // 停止音频输出
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        if (m_audioSink) {
            m_audioSink->stop();
            m_audioDevice = nullptr;
        }
#else
        if (m_audioOutput) {
            m_audioOutput->stop();
            m_audioDevice = nullptr;
        }
#endif
    }
}

void VideoDecodeThread::initAudio(int sampleRate, int channels)
{
    if (!m_audioEnabled) return;

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    QAudioFormat format;
    format.setSampleRate(sampleRate);
    format.setChannelCount(channels);
    format.setSampleFormat(QAudioFormat::Int16);

    QAudioDevice defaultDevice = QMediaDevices::defaultAudioOutput();
    if (!defaultDevice.isFormatSupported(format)) {
        qWarning() << "Audio format not supported";
    }

    m_audioSink = new QAudioSink(defaultDevice, format, this);
    m_audioDevice = m_audioSink->start();
#else
    QAudioFormat format;
    format.setSampleRate(sampleRate);
    format.setChannelCount(channels);
    format.setSampleSize(16);
    format.setCodec("audio/pcm");
    format.setByteOrder(QAudioFormat::LittleEndian);
    format.setSampleType(QAudioFormat::SignedInt);

    QAudioDeviceInfo deviceInfo = QAudioDeviceInfo::defaultOutputDevice();
    if (!deviceInfo.isFormatSupported(format)) {
        qWarning() << "Audio format not supported, using default";
        format = deviceInfo.nearestFormat(format);
    }

    m_audioOutput = new QAudioOutput(deviceInfo, format, this);
    m_audioDevice = m_audioOutput->start();
#endif
}

void VideoDecodeThread::playAudioFrame(AVFrame *frame)
{
    if (!m_audioEnabled || !m_audioDevice) return;

    int outSamples = frame->nb_samples;
    uint8_t *outBuffer = (uint8_t *)av_malloc(outSamples * 2 * 2);
    uint8_t *outData[1] = { outBuffer };

    swr_convert(m_swrCtx, outData, outSamples,
                (const uint8_t **)frame->extended_data, frame->nb_samples);

    int dataSize = outSamples * 2 * 2;
    m_audioDevice->write((const char *)outBuffer, dataSize);

    av_free(outBuffer);
}

void VideoDecodeThread::run()
{
    m_running = true;

    avformat_network_init();

    AVDictionary *options = nullptr;
    av_dict_set(&options, "rtsp_transport", "tcp", 0);
    av_dict_set(&options, "stimeout", "5000000", 0);

    m_formatCtx = nullptr;
    int ret = avformat_open_input(&m_formatCtx, m_url.toUtf8().constData(), nullptr, &options);
    if (ret < 0) {
        char errbuf[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errbuf, sizeof(errbuf));
        emit error(QString("Cannot open stream: %1 (%2)").arg(m_url).arg(errbuf));
        av_dict_free(&options);
        return;
    }
    av_dict_free(&options);

    ret = avformat_find_stream_info(m_formatCtx, nullptr);
    if (ret < 0) {
        emit error("Cannot find stream info");
        return;
    }

    m_videoStreamIndex = -1;
    m_audioStreamIndex = -1;

    for (unsigned int i = 0; i < m_formatCtx->nb_streams; i++) {
        if (m_formatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && m_videoStreamIndex == -1) {
            m_videoStreamIndex = i;
        }
        if (m_formatCtx->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && m_audioStreamIndex == -1) {
            m_audioStreamIndex = i;
        }
    }

    auto initCodec = [&](int streamIndex, AVCodecContext *&codecCtx) -> bool {
        if (streamIndex == -1) return false;

        AVCodecParameters *codecParams = m_formatCtx->streams[streamIndex]->codecpar;
        const AVCodec *codec = avcodec_find_decoder(codecParams->codec_id);
        if (!codec) return false;

        codecCtx = avcodec_alloc_context3(codec);
        if (!codecCtx) return false;

        ret = avcodec_parameters_to_context(codecCtx, codecParams);
        if (ret < 0) return false;

        ret = avcodec_open2(codecCtx, codec, nullptr);
        return ret >= 0;
    };

    if (m_videoStreamIndex == -1 || !initCodec(m_videoStreamIndex, m_videoCodecCtx)) {
        emit error("No video stream or cannot init video codec");
        return;
    }

    // 音频解码器始终初始化，以便后续可以动态启用音频
    if (m_audioStreamIndex != -1) {
        if (initCodec(m_audioStreamIndex, m_audioCodecCtx)) {
#if LIBAVUTIL_VERSION_INT >= AV_VERSION_INT(57, 28, 100)
            AVChannelLayout out_ch_layout = AV_CHANNEL_LAYOUT_STEREO;
            AVChannelLayout in_ch_layout = m_audioCodecCtx->ch_layout;

            int swr_ret = swr_alloc_set_opts2(&m_swrCtx,
                                              &out_ch_layout, AV_SAMPLE_FMT_S16, m_audioCodecCtx->sample_rate,
                                              &in_ch_layout, m_audioCodecCtx->sample_fmt, m_audioCodecCtx->sample_rate,
                                              0, nullptr);
            if (swr_ret < 0) {
                emit error("Cannot allocate swr context");
                return;
            }
#else
            m_swrCtx = swr_alloc_set_opts(nullptr,
                                          av_get_default_channel_layout(2),
                                          AV_SAMPLE_FMT_S16,
                                          m_audioCodecCtx->sample_rate,
                                          av_get_default_channel_layout(m_audioCodecCtx->channels),
                                          m_audioCodecCtx->sample_fmt,
                                          m_audioCodecCtx->sample_rate,
                                          0, nullptr);
#endif
            swr_init(m_swrCtx);
            // 如果初始启用音频，则初始化音频输出
            if (m_audioEnabled) {
                initAudio(m_audioCodecCtx->sample_rate, 2);
            }
        }
    }

    m_frame = av_frame_alloc();
    m_rgbFrame = av_frame_alloc();

    int width = m_videoCodecCtx->width;
    int height = m_videoCodecCtx->height;

    int numBytes = av_image_get_buffer_size(AV_PIX_FMT_RGB32, width, height, 1);
    m_rgbBuffer = (uint8_t *)av_malloc(numBytes * sizeof(uint8_t));
    av_image_fill_arrays(m_rgbFrame->data, m_rgbFrame->linesize, m_rgbBuffer,
                         AV_PIX_FMT_RGB32, width, height, 1);

    m_swsCtx = sws_getContext(width, height, m_videoCodecCtx->pix_fmt,
                              width, height, AV_PIX_FMT_RGB32,
                              SWS_BILINEAR, nullptr, nullptr, nullptr);

    // 音频帧始终分配，以便后续可以动态启用音频
    if (m_audioStreamIndex != -1) {
        m_audioFrame = av_frame_alloc();
    }

    AVPacket *packet = av_packet_alloc();

    int consecutiveErrors = 0;
    while (m_running) {
        ret = av_read_frame(m_formatCtx, packet);
        if (ret < 0) {
            consecutiveErrors++;
            if (consecutiveErrors > 100) {
                emit error("Stream disconnected");
                break;
            }
            QThread::msleep(50);
            continue;
        }
        consecutiveErrors = 0;

        if (packet->stream_index == m_videoStreamIndex) {
            ret = avcodec_send_packet(m_videoCodecCtx, packet);
            if (ret >= 0) {
                ret = avcodec_receive_frame(m_videoCodecCtx, m_frame);
                if (ret >= 0) {
                    sws_scale(m_swsCtx, m_frame->data, m_frame->linesize,
                              0, height, m_rgbFrame->data, m_rgbFrame->linesize);

                    QImage img(m_rgbFrame->data[0], width, height, QImage::Format_RGB32);
                    emit frameReady(img.copy());
                }
            }
        }

        // 音频解码始终进行，只是输出受m_audioEnabled控制
        if (packet->stream_index == m_audioStreamIndex && m_audioCodecCtx) {
            ret = avcodec_send_packet(m_audioCodecCtx, packet);
            if (ret >= 0) {
                ret = avcodec_receive_frame(m_audioCodecCtx, m_audioFrame);
                if (ret >= 0 && m_audioEnabled) {
                    playAudioFrame(m_audioFrame);
                }
            }
        }

        av_packet_unref(packet);
    }

    av_packet_free(&packet);

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    if (m_audioSink) m_audioSink->stop();
#else
    if (m_audioOutput) m_audioOutput->stop();
#endif

    sws_freeContext(m_swsCtx);
    av_free(m_rgbBuffer);
    av_frame_free(&m_rgbFrame);
    av_frame_free(&m_frame);
    av_frame_free(&m_audioFrame);
    avcodec_free_context(&m_videoCodecCtx);
    avcodec_free_context(&m_audioCodecCtx);
    swr_free(&m_swrCtx);
    avformat_close_input(&m_formatCtx);
    avformat_network_deinit();
}
