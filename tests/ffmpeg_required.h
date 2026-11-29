#ifndef UNABARA_TESTS_FFMPEG_REQUIRED_H
#define UNABARA_TESTS_FFMPEG_REQUIRED_H

#include <QtGlobal>
#include <QtTest>

// The end-to-end export tests need a real FFmpeg (and ffprobe, and specific
// encoders/filters). On a developer machine without one they skip — the
// suites must stay runnable anywhere. In CI that is the wrong default: a
// skipped test still reports "Passed", so a runner without FFmpeg, or with
// an FFmpeg the probe misreads, turns the whole export pipeline's coverage
// off without a single red mark. (Both happened: the Linux job had no
// FFmpeg installed, and FFmpeg 8's reformatted -filters listing made every
// colour-grade test skip.)
//
// So the CI jobs set UNABARA_REQUIRE_FFMPEG=1, and every FFmpeg-availability
// guard goes through this macro: skip without the variable, FAIL with it.
// Use it in place of QSKIP for those guards — never for skips that are
// legitimate everywhere (platform limits, fixtures not in the repo).
inline bool unabaraFfmpegRequired()
{
    const QByteArray v = qgetenv("UNABARA_REQUIRE_FFMPEG");
    return !v.isEmpty() && v != "0";
}

#define UNABARA_SKIP_WITHOUT_FFMPEG(reason)                                   \
    do {                                                                      \
        if (unabaraFfmpegRequired())                                          \
            QFAIL(reason);                                                    \
        QSKIP(reason);                                                        \
    } while (false)

#endif // UNABARA_TESTS_FFMPEG_REQUIRED_H
