#include "include/core/video_probe.h"
#include "include/core/ffmpeg_probe.h"

#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>

#include <cmath>
#include <numeric>

namespace {

// ffprobe emits numbers as JSON strings ("duration": "120.500000") — accept
// both string and numeric forms.
double jsonToDouble(const QJsonValue& v, double fallback = -1.0)
{
    if (v.isDouble())
        return v.toDouble();
    if (v.isString()) {
        bool ok = false;
        const double d = v.toString().toDouble(&ok);
        if (ok)
            return d;
    }
    return fallback;
}

qint64 jsonToLongLong(const QJsonValue& v, qint64 fallback = -1)
{
    if (v.isDouble())
        return static_cast<qint64>(v.toDouble());
    if (v.isString()) {
        bool ok = false;
        const qint64 n = v.toString().toLongLong(&ok);
        if (ok)
            return n;
    }
    return fallback;
}

// "30000/1001" → (30000, 1001); false when absent/degenerate ("0/0").
bool parseRational(const QString& s, int& num, int& den)
{
    const int slash = s.indexOf(QLatin1Char('/'));
    bool okNum = false;
    bool okDen = true;
    int n = 0;
    int d = 1;
    if (slash < 0) {
        n = s.toInt(&okNum);
    } else {
        n = s.left(slash).toInt(&okNum);
        d = s.mid(slash + 1).toInt(&okDen);
    }
    if (!okNum || !okDen || n <= 0 || d <= 0)
        return false;
    num = n;
    den = d;
    return true;
}

QDateTime parseCreationTime(const QString& s)
{
    QDateTime dt = QDateTime::fromString(s, Qt::ISODateWithMs);
    if (!dt.isValid())
        dt = QDateTime::fromString(s, Qt::ISODate);
    if (dt.isValid())
        dt = dt.toUTC();
    return dt;
}

int bitDepthFromStream(const QJsonObject& stream, const QString& pixFmt)
{
    const qint64 raw = jsonToLongLong(stream.value(QStringLiteral("bits_per_raw_sample")), -1);
    if (raw > 0)
        return static_cast<int>(raw);
    // Fall back to the pix_fmt name: yuv420p10le, gbrp12be, yuv444p16 …
    const QRegularExpression re(QStringLiteral("p(\\d{1,2})(?:le|be)?$"));
    const QRegularExpressionMatch m = re.match(pixFmt);
    if (m.hasMatch()) {
        const int bits = m.captured(1).toInt();
        if (bits >= 8 && bits <= 16)
            return bits;
    }
    return 8;
}

// Display rotation: Qt-era files put it in side_data_list ("rotation", often
// negative); older MP4s use the "rotate" stream tag. Normalized to 0..359.
int rotationFromStream(const QJsonObject& stream)
{
    int rotation = 0;
    const QJsonArray sideData = stream.value(QStringLiteral("side_data_list")).toArray();
    for (const QJsonValue& sdVal : sideData) {
        const QJsonObject sd = sdVal.toObject();
        if (sd.contains(QStringLiteral("rotation"))) {
            rotation = static_cast<int>(std::lround(
                jsonToDouble(sd.value(QStringLiteral("rotation")), 0.0)));
            break;
        }
    }
    if (rotation == 0) {
        const QJsonObject tags = stream.value(QStringLiteral("tags")).toObject();
        if (tags.contains(QStringLiteral("rotate")))
            rotation = static_cast<int>(std::lround(
                jsonToDouble(tags.value(QStringLiteral("rotate")), 0.0)));
    }
    rotation = ((rotation % 360) + 360) % 360;
    // Snap to the quarter turns containers actually use.
    if (rotation % 90 != 0)
        rotation = 0;
    return rotation;
}

} // namespace

double VideoProbe::parseTimecodeToSecondsOfDay(const QString& timecode)
{
    // HH:MM:SS:FF, or HH:MM:SS;FF for drop-frame. Frames are ignored (see
    // the header note). The frame field can be 3 digits: av_timecode
    // formats with %02d, which widens past 99 for 120/240 fps footage.
    const QRegularExpression re(
        QStringLiteral("^(\\d{2}):(\\d{2}):(\\d{2})[:;](\\d{2,3})$"));
    const QRegularExpressionMatch m = re.match(timecode.trimmed());
    if (!m.hasMatch())
        return -1.0;
    const int hours = m.captured(1).toInt();
    const int minutes = m.captured(2).toInt();
    const int seconds = m.captured(3).toInt();
    return hours * 3600.0 + minutes * 60.0 + seconds;
}

bool VideoProbe::nominalFromAverage(double avgFps, int& fpsNum, int& fpsDen)
{
    if (!(avgFps > 0.0))
        return false;

    // Ascending. `capture` marks the rates cameras commonly shoot at; 48
    // and 100 are recognised when a clip is at them (step 1) but are not
    // rates to round an unrelated average up to (step 2).
    static constexpr struct { int num; int den; bool capture; } kStandardRates[] = {
        {24000, 1001, true}, {24, 1, true}, {25, 1, true},
        {30000, 1001, true}, {30, 1, true}, {48, 1, false}, {50, 1, true},
        {60000, 1001, true}, {60, 1, true}, {100, 1, false},
        {120000, 1001, true}, {120, 1, true}, {240000, 1001, true}, {240, 1, true},
    };

    // 1. A standard rate within 2 %: the clip is that rate plus jitter.
    double bestError = 0.02;
    bool snapped = false;
    for (const auto& rate : kStandardRates) {
        const double fps = static_cast<double>(rate.num) / rate.den;
        const double error = std::fabs(fps - avgFps) / fps;
        if (error < bestError) {
            bestError = error;
            fpsNum = rate.num;
            fpsDen = rate.den;
            snapped = true;
        }
    }
    if (snapped)
        return true;

    // 2. Otherwise the next common capture rate UP. A variable-rate clip's
    // average sits below the cadence of its full-rate stretches (30 fps
    // footage that slows to 22 in low light averages ~27): a grid at the
    // average has fewer slots there than the clip has frames, so real
    // frames get dropped — visible judder in footage that was smooth. A
    // grid at or above the average only ever duplicates frames in the slow
    // stretches, which any grid does.
    for (const auto& rate : kStandardRates) {
        if (rate.capture && static_cast<double>(rate.num) / rate.den >= avgFps) {
            fpsNum = rate.num;
            fpsDen = rate.den;
            return true;
        }
    }

    // 3. Above every standard rate: the average itself, three decimals.
    const int milli = qMax(1, qRound(avgFps * 1000.0));
    const int divisor = std::gcd(milli, 1000);
    fpsNum = milli / divisor;
    fpsDen = 1000 / divisor;
    return true;
}

VideoProbe::Result VideoProbe::parseFfprobeJson(const QByteArray& json)
{
    Result r;

    if (json.trimmed().isEmpty()) {
        r.error = QStringLiteral("empty ffprobe output");
        return r;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        r.error = QStringLiteral("ffprobe JSON parse error: %1")
                      .arg(parseError.errorString());
        return r;
    }

    const QJsonObject root = doc.object();
    const QJsonObject format = root.value(QStringLiteral("format")).toObject();
    const QJsonArray streams = root.value(QStringLiteral("streams")).toArray();

    // Pick the real video stream: skip attached pictures (cover art shows up
    // as a video stream with disposition.attached_pic = 1).
    QJsonObject video;
    bool haveVideo = false;
    QString timecodeStr;
    for (const QJsonValue& sVal : streams) {
        const QJsonObject s = sVal.toObject();
        const QString type = s.value(QStringLiteral("codec_type")).toString();
        const QJsonObject tags = s.value(QStringLiteral("tags")).toObject();

        if (!haveVideo && type == QLatin1String("video")) {
            const QJsonObject disposition =
                s.value(QStringLiteral("disposition")).toObject();
            if (disposition.value(QStringLiteral("attached_pic")).toInt() != 1) {
                video = s;
                haveVideo = true;
            }
        } else if (!r.hasAudio && type == QLatin1String("audio")) {
            r.hasAudio = true;
            r.audioCodec = s.value(QStringLiteral("codec_name")).toString();
        }

        // Timecode: a tmcd/data stream wins (GoPro, pro cameras)…
        if (timecodeStr.isEmpty()
            && (s.value(QStringLiteral("codec_name")).toString() == QLatin1String("tmcd")
                || type == QLatin1String("data"))
            && tags.contains(QStringLiteral("timecode"))) {
            timecodeStr = tags.value(QStringLiteral("timecode")).toString();
        }
    }

    if (!haveVideo) {
        r.error = QStringLiteral("no video stream");
        return r;
    }

    const QJsonObject videoTags = video.value(QStringLiteral("tags")).toObject();
    const QJsonObject formatTags = format.value(QStringLiteral("tags")).toObject();

    // …then the video stream's own timecode tag, then the container's.
    if (timecodeStr.isEmpty())
        timecodeStr = videoTags.value(QStringLiteral("timecode")).toString();
    if (timecodeStr.isEmpty())
        timecodeStr = formatTags.value(QStringLiteral("timecode")).toString();
    if (!timecodeStr.isEmpty())
        r.timecodeSecondsOfDay = parseTimecodeToSecondsOfDay(timecodeStr);

    // Geometry, rotation-applied.
    const int codedWidth = static_cast<int>(
        jsonToLongLong(video.value(QStringLiteral("width")), 0));
    const int codedHeight = static_cast<int>(
        jsonToLongLong(video.value(QStringLiteral("height")), 0));
    r.rotation = rotationFromStream(video);
    if (r.rotation == 90 || r.rotation == 270) {
        r.width = codedHeight;
        r.height = codedWidth;
    } else {
        r.width = codedWidth;
        r.height = codedHeight;
    }

    // Frame rate: r_frame_rate as an exact rational; avg_frame_rate only as
    // a double for the VFR comparison.
    parseRational(video.value(QStringLiteral("r_frame_rate")).toString(),
                  r.fpsNum, r.fpsDen);
    int avgNum = 0;
    int avgDen = 1;
    if (parseRational(video.value(QStringLiteral("avg_frame_rate")).toString(),
                      avgNum, avgDen))
        r.avgFps = static_cast<double>(avgNum) / avgDen;
    if (r.fpsNum > 0 && r.avgFps > 0.0) {
        const double nominal = r.fps();
        r.vfr = std::fabs(nominal - r.avgFps) / nominal > 0.005;
    }
    r.nbFrames = jsonToLongLong(video.value(QStringLiteral("nb_frames")), -1);
    r.videoStreamDurationSeconds =
        jsonToDouble(video.value(QStringLiteral("duration")), -1.0);

    // A timebase reported as the frame rate (see Result::fpsNum): fall back
    // to the average. The clip stays flagged VFR — its timestamps are
    // irregular whatever grid they are conformed to.
    if (r.fps() > kMaxNominalFps && r.avgFps <= 0.0) {
        // No average reported either. The same quantity can still be had
        // from the stream's own frame count and duration when it has both.
        if (r.nbFrames > 0 && r.videoStreamDurationSeconds > 0.0) {
            r.avgFps = r.nbFrames / r.videoStreamDurationSeconds;
            r.vfr = true;
        } else {
            // Nothing to go on (typically Matroska with jittered
            // timestamps): assume a rate rather than lay frames on a
            // 1000 fps grid, and say so (Result::fpsAssumed).
            r.fpsNum = kAssumedFpsNum;
            r.fpsDen = kAssumedFpsDen;
            r.vfr = true;
            r.fpsAssumed = true;
        }
    }
    if (r.vfr && r.fps() > kMaxNominalFps)
        nominalFromAverage(r.avgFps, r.fpsNum, r.fpsDen);
    // Video stream start offset (0 when ffprobe reports none). Kept signed
    // and un-clamped: a negative start_time is passed through as-is and the
    // composite seek clamps at 0.
    r.startTimeSeconds =
        jsonToDouble(video.value(QStringLiteral("start_time")), 0.0);

    r.durationSeconds = jsonToDouble(format.value(QStringLiteral("duration")), -1.0);
    if (r.durationSeconds <= 0.0)
        r.durationSeconds = jsonToDouble(video.value(QStringLiteral("duration")), -1.0);

    r.codec = video.value(QStringLiteral("codec_name")).toString();
    r.pixFmt = video.value(QStringLiteral("pix_fmt")).toString();
    r.bitDepth = bitDepthFromStream(video, r.pixFmt);
    r.colorSpace = video.value(QStringLiteral("color_space")).toString();
    r.colorTransfer = video.value(QStringLiteral("color_transfer")).toString();
    r.colorPrimaries = video.value(QStringLiteral("color_primaries")).toString();
    r.colorRange = video.value(QStringLiteral("color_range")).toString();

    // Creation time: container tag preferred, stream tag as fallback.
    QString creation = formatTags.value(QStringLiteral("creation_time")).toString();
    if (creation.isEmpty())
        creation = videoTags.value(QStringLiteral("creation_time")).toString();
    if (!creation.isEmpty())
        r.creationTimeUtc = parseCreationTime(creation);

    r.ok = true;
    return r;
}

VideoProbe::Result VideoProbe::probe(const QString& videoPath)
{
    Result r;
    if (videoPath.isEmpty()) {
        r.error = QStringLiteral("empty video path");
        return r;
    }

    const QString ffprobePath = FFmpegProbe::instance()->ffprobePath();
    if (ffprobePath.isEmpty()) {
        r.error = QStringLiteral("ffprobe not found");
        return r;
    }

    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    const QStringList args{
        QStringLiteral("-v"), QStringLiteral("quiet"),
        QStringLiteral("-print_format"), QStringLiteral("json"),
        QStringLiteral("-show_format"),
        QStringLiteral("-show_streams"),
        videoPath};

    process.start(ffprobePath, args);
    if (!process.waitForFinished(10000)) {
        qWarning() << "VideoProbe: ffprobe timed out for" << videoPath;
        process.kill();
        process.waitForFinished(1000);
        r.error = QStringLiteral("ffprobe timed out");
        return r;
    }

    return parseFfprobeJson(process.readAllStandardOutput());
}
