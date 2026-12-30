#pragma once

#include <QtGlobal>

// 单个动画通道，支持定长缓动与指数阻尼平滑
struct ExTabAnimatedValue {
    enum class Curve {
        Linear,
        FastOutSlowIn // cubic-bezier(0.2, 0.0, 0.0, 1.0)
    };

    enum class Mode {
        Tween,
        SmoothDamp
    };

    qreal current = 0.0;
    qreal start = 0.0;
    qreal target = 0.0;
    qint64 startTimeMs = 0;
    qint64 lastStepTimeMs = 0;
    int durationMs = 0;
    qreal tauMs = 48.0;
    bool active = false;
    Curve curve = Curve::FastOutSlowIn;
    Mode mode = Mode::Tween;

    void snapTo(qreal value);
    void animateTo(qreal value, qint64 nowMs, int durMs, Curve c = Curve::FastOutSlowIn);
    void smoothDampTo(qreal value, qint64 nowMs, qreal dampTauMs = 48.0);
    bool step(qint64 nowMs);

    static qreal easeFastOutSlowIn(qreal t);
};
