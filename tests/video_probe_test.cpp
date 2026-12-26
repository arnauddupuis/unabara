// Tests for VideoProbe::parseFfprobeJson (include/core/video_probe.h) — the
// pure parser behind the one-ffprobe-call metadata probe. Fixtures are
// synthetic ffprobe JSON embedded in this file (tests/data is untracked and
// absent on CI, so nothing here may depend on it); they mirror real outputs:
// a GoPro-style file (tmcd stream + creation_time), an HLG 10-bit file, a
// plain bt709 mp4 with audio, a rotated phone clip, a VFR clip, drop-frame
// timecode, and malformed input. One optional end-to-end probe of the local
// test video is QSKIP-guarded on ffprobe/file availability.

#include <QtTest>

#include "include/core/ffmpeg_info.h"
#include "include/core/ffmpeg_probe.h"
#include "include/core/video_clip.h"
#include "include/core/video_probe.h"

// ffprobe emits numeric fields as JSON strings; the fixtures do the same.
static const char kGoProJson[] = R"JSON({
    "streams": [
        {
            "index": 0,
            "codec_name": "hevc",
            "codec_type": "video",
            "width": 3840,
            "height": 2160,
            "pix_fmt": "yuvj420p",
            "color_range": "pc",
            "color_space": "bt709",
            "color_transfer": "bt709",
            "color_primaries": "bt709",
            "r_frame_rate": "60000/1001",
            "avg_frame_rate": "60000/1001",
            "duration": "120.520400",
            "nb_frames": "7225",
            "disposition": { "attached_pic": 0 },
            "tags": { "creation_time": "2026-07-15T08:30:00.000000Z" }
        },
        {
            "index": 1,
            "codec_name": "aac",
            "codec_type": "audio",
            "tags": { "creation_time": "2026-07-15T08:30:00.000000Z" }
        },
        {
            "index": 3,
            "codec_name": "tmcd",
            "codec_type": "data",
            "tags": { "timecode": "10:39:52:29" }
        }
    ],
    "format": {
        "duration": "120.520400",
        "tags": { "creation_time": "2026-07-15T08:30:00.000000Z" }
    }
})JSON";

static const char kHlg10BitJson[] = R"JSON({
    "streams": [
        {
            "codec_name": "hevc",
            "codec_type": "video",
            "width": 3840,
            "height": 2160,
            "pix_fmt": "yuv420p10le",
            "bits_per_raw_sample": "10",
            "color_range": "tv",
            "color_space": "bt2020nc",
            "color_transfer": "arib-std-b67",
            "color_primaries": "bt2020",
            "r_frame_rate": "25/1",
            "avg_frame_rate": "25/1",
            "nb_frames": "750",
            "disposition": { "attached_pic": 0 }
        }
    ],
    "format": { "duration": "30.000000" }
})JSON";

static const char kPlainMp4Json[] = R"JSON({
    "streams": [
        {
            "codec_name": "h264",
            "codec_type": "video",
            "width": 1920,
            "height": 1080,
            "pix_fmt": "yuv420p",
            "color_range": "tv",
            "color_space": "bt709",
            "color_transfer": "bt709",
            "color_primaries": "bt709",
            "r_frame_rate": "30/1",
            "avg_frame_rate": "30/1",
            "nb_frames": "900",
            "disposition": { "attached_pic": 0 }
        },
        {
            "codec_name": "aac",
            "codec_type": "audio"
        }
    ],
    "format": { "duration": "30.000000" }
})JSON";

static const char kRotatedPhoneJson[] = R"JSON({
    "streams": [
        {
            "codec_name": "h264",
            "codec_type": "video",
            "width": 1920,
            "height": 1080,
            "pix_fmt": "yuv420p",
            "r_frame_rate": "30/1",
            "avg_frame_rate": "30/1",
            "disposition": { "attached_pic": 0 },
            "side_data_list": [
                { "side_data_type": "Display Matrix", "rotation": -90 }
            ]
        }
    ],
    "format": { "duration": "12.000000" }
})JSON";

static const char kVfrJson[] = R"JSON({
    "streams": [
        {
            "codec_name": "h264",
            "codec_type": "video",
            "width": 1280,
            "height": 720,
            "pix_fmt": "yuv420p",
            "r_frame_rate": "30/1",
            "avg_frame_rate": "25/1",
            "disposition": { "attached_pic": 0 }
        }
    ],
    "format": { "duration": "10.000000" }
})JSON";

static const char kDropFrameJson[] = R"JSON({
    "streams": [
        {
            "codec_name": "prores",
            "codec_type": "video",
            "width": 1920,
            "height": 1080,
            "pix_fmt": "yuv422p10le",
            "r_frame_rate": "30000/1001",
            "avg_frame_rate": "30000/1001",
            "disposition": { "attached_pic": 0 },
            "tags": { "timecode": "00:59:30;15" }
        }
    ],
    "format": { "duration": "5.000000" }
})JSON";

static const char kAudioOnlyJson[] = R"JSON({
    "streams": [
        { "codec_name": "mp3", "codec_type": "audio" }
    ],
    "format": { "duration": "180.0" }
})JSON";

class VideoProbeTest : public QObject
{
    Q_OBJECT

private slots:
    void goProStyle();
    void hlg10Bit();
    void plainMp4();
    void rotatedPhoneClip();
    void vfrDetection();
    void ffmpegFilterListing_data();
    void ffmpegFilterListing();
    void ffmpegEncoderListing();
    void ffmpegCapabilityList();
    void codecDisplayNames();
    void degenerateNominalRate_data();
    void degenerateNominalRate();
    void nominalFromAverage_data();
    void nominalFromAverage();
    void dropFrameTimecode();
    void coverArtSkipped();
    void malformedJson_data();
    void malformedJson();
    void timecodeParsing_data();
    void timecodeParsing();
    void endToEndLocalVideo();
};

void VideoProbeTest::goProStyle()
{
    const VideoProbe::Result r =
        VideoProbe::parseFfprobeJson(QByteArray(kGoProJson));
    QVERIFY(r.ok);
    QCOMPARE(r.codec, QStringLiteral("hevc"));
    QCOMPARE(r.width, 3840);
    QCOMPARE(r.height, 2160);
    QCOMPARE(r.rotation, 0);
    // Exact rational, never a double round-trip.
    QCOMPARE(r.fpsNum, 60000);
    QCOMPARE(r.fpsDen, 1001);
    QVERIFY(!r.vfr);
    QCOMPARE(r.nbFrames, Q_INT64_C(7225));
    QCOMPARE(r.durationSeconds, 120.5204);
    // The video STREAM's own duration, kept apart from the format duration.
    QCOMPARE(r.videoStreamDurationSeconds, 120.5204);
    QVERIFY(r.hasAudio);
    QCOMPARE(r.audioCodec, QStringLiteral("aac"));
    // tmcd stream timecode, frames ignored: 10:39:52.
    QCOMPARE(r.timecodeSecondsOfDay, 10 * 3600.0 + 39 * 60.0 + 52.0);
    // creation_time as a UTC instant.
    QVERIFY(r.creationTimeUtc.isValid());
    QCOMPARE(r.creationTimeUtc.timeSpec(), Qt::UTC);
    QCOMPARE(r.creationTimeUtc,
             QDateTime(QDate(2026, 7, 15), QTime(8, 30, 0), QTimeZone::utc()));
}

void VideoProbeTest::hlg10Bit()
{
    const VideoProbe::Result r =
        VideoProbe::parseFfprobeJson(QByteArray(kHlg10BitJson));
    QVERIFY(r.ok);
    QCOMPARE(r.pixFmt, QStringLiteral("yuv420p10le"));
    QCOMPARE(r.bitDepth, 10);
    QCOMPARE(r.colorTransfer, QStringLiteral("arib-std-b67"));
    QCOMPARE(r.colorSpace, QStringLiteral("bt2020nc"));
    QCOMPARE(r.colorPrimaries, QStringLiteral("bt2020"));
    QCOMPARE(r.colorRange, QStringLiteral("tv"));
    QVERIFY(!r.hasAudio);
    QCOMPARE(r.timecodeSecondsOfDay, -1.0);
    QVERIFY(!r.creationTimeUtc.isValid());
}

void VideoProbeTest::plainMp4()
{
    const VideoProbe::Result r =
        VideoProbe::parseFfprobeJson(QByteArray(kPlainMp4Json));
    QVERIFY(r.ok);
    QCOMPARE(r.codec, QStringLiteral("h264"));
    QCOMPARE(r.bitDepth, 8);
    QCOMPARE(r.colorSpace, QStringLiteral("bt709"));
    QCOMPARE(r.fpsNum, 30);
    QCOMPARE(r.fpsDen, 1);
    QCOMPARE(r.fps(), 30.0);
    QVERIFY(!r.vfr);
    QVERIFY(r.hasAudio);
    QCOMPARE(r.audioCodec, QStringLiteral("aac"));
    QCOMPARE(r.durationSeconds, 30.0);
    // No stream-level duration in this file: unknown, not the format's.
    QCOMPARE(r.videoStreamDurationSeconds, -1.0);
}

void VideoProbeTest::rotatedPhoneClip()
{
    const VideoProbe::Result r =
        VideoProbe::parseFfprobeJson(QByteArray(kRotatedPhoneJson));
    QVERIFY(r.ok);
    // -90 normalizes to 270; 90/270 swap the display dimensions.
    QCOMPARE(r.rotation, 270);
    QCOMPARE(r.width, 1080);
    QCOMPARE(r.height, 1920);
}

void VideoProbeTest::degenerateNominalRate_data()
{
    QTest::addColumn<QString>("rFrameRate");
    QTest::addColumn<QString>("avgFrameRate");
    QTest::addColumn<QString>("streamCounts"); // extra stream keys, or empty
    QTest::addColumn<int>("expectedNum");
    QTest::addColumn<int>("expectedDen");
    QTest::addColumn<bool>("expectedVfr");
    QTest::addColumn<bool>("expectedAssumed");

    const QString counts =
        QStringLiteral("\"nb_frames\": \"240\", \"duration\": \"7.983560\",");

    // Irregular timestamps: ffprobe reports the stream TIMEBASE as
    // r_frame_rate. Laying frames on that grid means a 90000 fps export.
    QTest::newRow("90 kHz timebase, ~30 fps")
        << "90000/1" << "240000/7984" << counts << 30 << 1 << true << false;
    QTest::newRow("90 kHz timebase, ~29.97 fps")
        << "90000/1" << "2997/100" << counts << 30000 << 1001 << true << false;
    QTest::newRow("QuickTime 600 timescale, ~59.9 fps")
        << "600/1" << "5990/100" << counts << 60000 << 1001 << true << false;
    // An average near no standard rate goes UP to the next one.
    QTest::newRow("millisecond timebase, odd average")
        << "1000/1" << "273/10" << counts << 30000 << 1001 << true << false;
    // A real, plausible nominal rate is never touched — VFR or not.
    QTest::newRow("vfr at a real 120 fps nominal")
        << "120/1" << "9960/317" << counts << 120 << 1 << true << false;
    QTest::newRow("vfr at exactly the 240 fps ceiling")
        << "240/1" << "200/1" << counts << 240 << 1 << true << false;
    QTest::newRow("constant 240 fps")
        << "240/1" << "240/1" << counts << 240 << 1 << false << false;
    // A genuine constant high-speed rate above the ceiling is not a
    // timebase: it has an average that agrees with it.
    QTest::newRow("constant 480 fps")
        << "480/1" << "480/1" << counts << 480 << 1 << false << false;
    // No average reported, but the stream's frame count and duration give
    // one (240 / 7.98356 = 30.06): a real rate, not an assumption.
    QTest::newRow("timebase, average derived from frame count")
        << "90000/1" << "0/0" << counts << 30 << 1 << true << false;
    // Nothing at all to take a rate from (the Matroska case): the default
    // is assumed, and flagged so the UI can say so.
    QTest::newRow("timebase with nothing to derive a rate from")
        << "1000/1" << "0/0" << QString() << 30 << 1 << true << true;
    // A plausible nominal rate with no average is simply trusted.
    QTest::newRow("plain rate without an average")
        << "25/1" << "0/0" << QString() << 25 << 1 << false << false;
}

void VideoProbeTest::degenerateNominalRate()
{
    QFETCH(QString, rFrameRate);
    QFETCH(QString, avgFrameRate);
    QFETCH(QString, streamCounts);
    QFETCH(int, expectedNum);
    QFETCH(int, expectedDen);
    QFETCH(bool, expectedVfr);
    QFETCH(bool, expectedAssumed);

    const QString json = QStringLiteral(R"JSON({
        "streams": [ { "codec_name": "h264", "codec_type": "video",
                       "width": 1920, "height": 1080, "pix_fmt": "yuv420p",
                       "r_frame_rate": "%1", "avg_frame_rate": "%2",
                       %3
                       "disposition": { "attached_pic": 0 } } ],
        "format": { "duration": "8.000000" }
    })JSON").arg(rFrameRate, avgFrameRate, streamCounts);
    const VideoProbe::Result r = VideoProbe::parseFfprobeJson(json.toUtf8());
    QVERIFY(r.ok);
    QCOMPARE(r.fpsNum, expectedNum);
    QCOMPARE(r.fpsDen, expectedDen);
    QCOMPARE(r.vfr, expectedVfr);
    QCOMPARE(r.fpsAssumed, expectedAssumed);

    // The flag reaches the clip (and so the Inspector badge and the export
    // warning), and a later probe that no longer assumes clears it.
    VideoClip clip(QStringLiteral("/videos/x.mkv"));
    clip.applyProbeResult(r);
    QCOMPARE(clip.fpsAssumed(), expectedAssumed);
    VideoProbe::Result plain = r;
    plain.fpsAssumed = false;
    clip.applyProbeResult(plain);
    QVERIFY(!clip.fpsAssumed());
}

void VideoProbeTest::nominalFromAverage_data()
{
    QTest::addColumn<double>("avg");
    QTest::addColumn<bool>("ok");
    QTest::addColumn<int>("num");
    QTest::addColumn<int>("den");

    QTest::newRow("30.06 -> 30") << 30.06 << true << 30 << 1;
    QTest::newRow("29.97 -> 30000/1001") << 29.97 << true << 30000 << 1001;
    QTest::newRow("23.98 -> 24000/1001") << 23.98 << true << 24000 << 1001;
    QTest::newRow("24.0 -> 24") << 24.0 << true << 24 << 1;
    QTest::newRow("59.5 -> 60000/1001") << 59.5 << true << 60000 << 1001;
    // Within 2 % wins even when that standard rate is just BELOW the
    // average (jitter around a real 30), rather than jumping to 48.
    QTest::newRow("30.5 -> 30") << 30.5 << true << 30 << 1;
    // Outside 2 % of every standard rate: the next standard rate UP, never
    // a grid below the clip's real cadence.
    QTest::newRow("27.03 -> 30000/1001") << 27.03 << true << 30000 << 1001;
    QTest::newRow("27.3 -> 30000/1001") << 27.3 << true << 30000 << 1001;
    QTest::newRow("13.793 -> 24000/1001") << 13.793 << true << 24000 << 1001;
    // 48 and 100 are recognised (snap) but never rounded up to.
    QTest::newRow("48.2 -> 48") << 48.2 << true << 48 << 1;
    QTest::newRow("31 -> 50") << 31.0 << true << 50 << 1;
    QTest::newRow("40 -> 50") << 40.0 << true << 50 << 1;
    QTest::newRow("70 -> 120000/1001") << 70.0 << true << 120000 << 1001;
    QTest::newRow("200 -> 240000/1001") << 200.0 << true << 240000 << 1001;
    // Above every standard rate: the average itself, reduced.
    QTest::newRow("300.5 -> 601/2") << 300.5 << true << 601 << 2;
    QTest::newRow("zero") << 0.0 << false << 7 << 9;
    QTest::newRow("negative") << -1.0 << false << 7 << 9;
}

void VideoProbeTest::nominalFromAverage()
{
    QFETCH(double, avg);
    QFETCH(bool, ok);
    QFETCH(int, num);
    QFETCH(int, den);
    int n = 7;
    int d = 9; // sentinels: untouched on failure
    QCOMPARE(VideoProbe::nominalFromAverage(avg, n, d), ok);
    QCOMPARE(n, num);
    QCOMPARE(d, den);
}

void VideoProbeTest::ffmpegFilterListing_data()
{
    QTest::addColumn<QString>("listing");

    // FFmpeg <= 7: three flag columns (timeline, slice threading, command).
    QTest::newRow("ffmpeg 7, three flags") << QStringLiteral(
        "Filters:\n"
        "  T.. = Timeline support\n"
        "  .S. = Slice threading\n"
        "  ..C = Command support\n"
        "  A = Audio input/output\n"
        "  V = Video input/output\n"
        "  N = Dynamic number and/or type of input/output\n"
        "  | = Source or sink filter\n"
        " ... abench            A->A       Benchmark part of a filtergraph.\n"
        " TSC lut3d             V->V       Adjust colors using a 3D LUT.\n"
        " ... sendcmd           V->V       Send commands to filters.\n"
        " TSC overlay           VV->V      Overlay a video source on top of the input.\n"
        " ..C colorchannelmixer V->V       Adjust colors by mixing color channels.\n"
        " ... nullsink          V->|       Do absolutely nothing with the input video.\n"
        " ... color             |->V       Provide an uniformly colored input.\n");
    // FFmpeg 8: the command column is gone — two flags. A parser that
    // insisted on three reported every filter as missing, and with it
    // every colour-grade test skipped.
    QTest::newRow("ffmpeg 8, two flags") << QStringLiteral(
        "Filters:\n"
        "  T.. = Timeline support\n"
        "  .S. = Slice threading\n"
        "  A = Audio input/output\n"
        "  V = Video input/output\n"
        "  N = Dynamic number and/or type of input/output\n"
        "  | = Source or sink filter\n"
        " .. abench            A->A       Benchmark part of a filtergraph.\n"
        " TS lut3d             V->V       Adjust colors using a 3D LUT.\n"
        " .. sendcmd           V->V       Send commands to filters.\n"
        " TS overlay           VV->V      Overlay a video source on top of the input.\n"
        " T. colorchannelmixer V->V       Adjust colors by mixing color channels.\n"
        " .. nullsink          V->|       Do absolutely nothing with the input video.\n"
        " .. color             |->V       Provide an uniformly colored input.\n");
    // Windows: the same listing arrives with CR/LF line ends.
    QTest::newRow("ffmpeg 8, CRLF") << QStringLiteral(
        "Filters:\r\n"
        "  T.. = Timeline support\r\n"
        "  .S. = Slice threading\r\n"
        "  A = Audio input/output\r\n"
        " .. abench            A->A       Benchmark part of a filtergraph.\r\n"
        " TS lut3d             V->V       Adjust colors using a 3D LUT.\r\n"
        " .. sendcmd           V->V       Send commands to filters.\r\n"
        " TS overlay           VV->V      Overlay a video source on top of the input.\r\n"
        " T. colorchannelmixer V->V       Adjust colors by mixing color channels.\r\n"
        " .. nullsink          V->|       Do absolutely nothing with the input video.\r\n"
        " .. color             |->V       Provide an uniformly colored input.\r\n");
}

void VideoProbeTest::ffmpegFilterListing()
{
    QFETCH(QString, listing);
    const QSet<QString> filters = FFmpegProbe::parseFilterNames(listing);
    // Exactly the entries — no legend line ("T.." / "A" / "|") leaks in.
    const QSet<QString> expected{
        QStringLiteral("abench"), QStringLiteral("lut3d"), QStringLiteral("sendcmd"),
        QStringLiteral("overlay"), QStringLiteral("colorchannelmixer"),
        QStringLiteral("nullsink"), QStringLiteral("color")};
    QCOMPARE(filters, expected);
}

// The Settings tab's encoder marks: one {name, present} entry per export
// codec, always the four of them in the order the row shows — an absent
// encoder is an entry with present = false (the row draws its cross), not
// a missing one.
void VideoProbeTest::ffmpegCapabilityList()
{
    const QVariantList list = FfmpegInfo::capabilityList(true, false, true, false);
    QCOMPARE(list.size(), 4);
    const QStringList names = { QStringLiteral("h264"), QStringLiteral("hevc"),
                                QStringLiteral("prores"), QStringLiteral("vp9") };
    const QList<bool> present = { true, false, true, false };
    for (int i = 0; i < 4; ++i) {
        const QVariantMap entry = list.at(i).toMap();
        QCOMPARE(entry.size(), 2);
        QCOMPARE(entry.value(QStringLiteral("name")).toString(), names.at(i));
        QCOMPARE(entry.value(QStringLiteral("present")).typeId(), int(QMetaType::Bool));
        QCOMPARE(entry.value(QStringLiteral("present")).toBool(), present.at(i));
    }
    // The same ids as the codec list, whatever its order.
    QStringList sorted = names, ids = FfmpegInfo::allCodecIds();
    sorted.sort();
    ids.sort();
    QCOMPARE(sorted, ids);
}

// The names the codec lists and the encoder marks show (display only: the
// ids stay what Config and the exporter use). Every codec id has a name of
// its own; an unknown id comes back unchanged rather than blank.
void VideoProbeTest::codecDisplayNames()
{
    QCOMPARE(FfmpegInfo::displayNameForCodec(QStringLiteral("h264")), QStringLiteral("H.264"));
    QCOMPARE(FfmpegInfo::displayNameForCodec(QStringLiteral("hevc")), QStringLiteral("HEVC (H.265)"));
    QCOMPARE(FfmpegInfo::displayNameForCodec(QStringLiteral("prores")), QStringLiteral("ProRes"));
    QCOMPARE(FfmpegInfo::displayNameForCodec(QStringLiteral("vp9")), QStringLiteral("VP9"));
    for (const QString& id : FfmpegInfo::allCodecIds())
        QVERIFY2(FfmpegInfo::displayNameForCodec(id) != id, qPrintable(id + QStringLiteral(" has no display name")));
    QCOMPARE(FfmpegInfo::displayNameForCodec(QStringLiteral("av1")), QStringLiteral("av1"));
}

void VideoProbeTest::ffmpegEncoderListing()
{
    const QString head = QStringLiteral(
        "Encoders:%1"
        " V..... = Video%1"
        " A..... = Audio%1"
        " .F.... = Frame-level multithreading%1"
        " ------%1"
        " V....D libx264              libx264 H.264 / AVC / MPEG-4 AVC (codec h264)%1"
        " V....D libx265              libx265 H.265 / HEVC (codec hevc)%1"
        " VF.... prores_ks            Apple ProRes (iCodec Pro) (codec prores)%1"
        " V....D libvpx-vp9           libvpx VP9 (codec vp9)%1"
        " A....D aac                  AAC (Advanced Audio Coding)%1");
    const QSet<QString> expected{
        QStringLiteral("libx264"), QStringLiteral("libx265"),
        QStringLiteral("prores_ks"), QStringLiteral("libvpx-vp9"), QStringLiteral("aac")};
    // Legend lines above the separator are not encoders; LF and CR/LF agree.
    QCOMPARE(FFmpegProbe::parseEncoderNames(head.arg(QStringLiteral("\n"))), expected);
    QCOMPARE(FFmpegProbe::parseEncoderNames(head.arg(QStringLiteral("\r\n"))), expected);
}

void VideoProbeTest::vfrDetection()
{
    const VideoProbe::Result r =
        VideoProbe::parseFfprobeJson(QByteArray(kVfrJson));
    QVERIFY(r.ok);
    QCOMPARE(r.fpsNum, 30);
    QCOMPARE(r.avgFps, 25.0);
    QVERIFY(r.vfr);
}

void VideoProbeTest::dropFrameTimecode()
{
    const VideoProbe::Result r =
        VideoProbe::parseFfprobeJson(QByteArray(kDropFrameJson));
    QVERIFY(r.ok);
    // Video-stream tag, drop-frame separator: 00:59:30 (frames ignored).
    QCOMPARE(r.timecodeSecondsOfDay, 59 * 60.0 + 30.0);
    QCOMPARE(r.bitDepth, 10);
}

void VideoProbeTest::coverArtSkipped()
{
    // An attached-picture "video" stream (cover art) must not be mistaken
    // for the real video stream.
    static const char json[] = R"JSON({
        "streams": [
            {
                "codec_name": "mjpeg",
                "codec_type": "video",
                "width": 600,
                "height": 600,
                "disposition": { "attached_pic": 1 }
            },
            {
                "codec_name": "h264",
                "codec_type": "video",
                "width": 1280,
                "height": 720,
                "pix_fmt": "yuv420p",
                "r_frame_rate": "24/1",
                "avg_frame_rate": "24/1",
                "disposition": { "attached_pic": 0 }
            }
        ],
        "format": {}
    })JSON";
    const VideoProbe::Result r = VideoProbe::parseFfprobeJson(QByteArray(json));
    QVERIFY(r.ok);
    QCOMPARE(r.codec, QStringLiteral("h264"));
    QCOMPARE(r.width, 1280);
}

void VideoProbeTest::malformedJson_data()
{
    QTest::addColumn<QByteArray>("json");

    QTest::newRow("empty")         << QByteArray();
    QTest::newRow("whitespace")    << QByteArray("   \n  ");
    QTest::newRow("truncated")     << QByteArray("{\"streams\": [{");
    QTest::newRow("not json")      << QByteArray("ffprobe: command not found");
    QTest::newRow("not an object") << QByteArray("[1, 2, 3]");
    QTest::newRow("no streams")    << QByteArray("{\"format\": {}}");
    QTest::newRow("audio only")    << QByteArray(kAudioOnlyJson);
}

void VideoProbeTest::malformedJson()
{
    QFETCH(QByteArray, json);
    // Must report failure, never crash.
    const VideoProbe::Result r = VideoProbe::parseFfprobeJson(json);
    QVERIFY(!r.ok);
    QVERIFY(!r.error.isEmpty());
}

void VideoProbeTest::timecodeParsing_data()
{
    QTest::addColumn<QString>("timecode");
    QTest::addColumn<double>("expected");

    QTest::newRow("midnight")    << "00:00:00:00" << 0.0;
    QTest::newRow("non-drop")    << "10:39:52:29" << 38392.0;
    QTest::newRow("drop-frame")  << "00:59:30;15" << 3570.0;
    // av_timecode formats frames with %02d, which widens to 3 digits past
    // frame 99 — 120/240 fps footage carries "HH:MM:SS:119"-style tags.
    QTest::newRow("3-digit frames 120fps") << "10:39:52:119" << 38392.0;
    QTest::newRow("4-digit frames rejected") << "10:39:52:1190" << -1.0;
    QTest::newRow("padded")      << " 12:00:00:00 " << 43200.0;
    QTest::newRow("garbage")     << "not a timecode" << -1.0;
    QTest::newRow("no frames")   << "10:39:52" << -1.0;
    QTest::newRow("empty")       << "" << -1.0;
}

void VideoProbeTest::timecodeParsing()
{
    QFETCH(QString, timecode);
    QFETCH(double, expected);
    QCOMPARE(VideoProbe::parseTimecodeToSecondsOfDay(timecode), expected);
}

void VideoProbeTest::endToEndLocalVideo()
{
    // Optional: real ffprobe run over the local test clip. Both the binary
    // and the clip are absent on CI (tests/videos is untracked), so skip
    // rather than fail.
    const QString videoPath =
        QDir(QStringLiteral(TEST_DATA_DIR))
            .filePath(QStringLiteral("../videos/Trimix_blue_hole.mp4"));
    if (!QFileInfo::exists(videoPath))
        QSKIP("Local test video not present");
    if (FFmpegProbe::instance()->ffprobePath().isEmpty())
        QSKIP("ffprobe not installed");

    const VideoProbe::Result r = VideoProbe::probe(videoPath);
    QVERIFY2(r.ok, qPrintable(r.error));
    // The v0.4 plan's baseline facts for this clip.
    QCOMPARE(r.codec, QStringLiteral("h264"));
    QCOMPARE(r.width, 1280);
    QCOMPARE(r.height, 720);
    QCOMPARE(r.fpsNum, 30);
    QCOMPARE(r.fpsDen, 1);
    QCOMPARE(r.pixFmt, QStringLiteral("yuv420p"));
    QCOMPARE(r.colorSpace, QStringLiteral("bt709"));
    QCOMPARE(r.bitDepth, 8);
    QVERIFY(r.durationSeconds > 0.0);
}

QTEST_GUILESS_MAIN(VideoProbeTest)
#include "video_probe_test.moc"
