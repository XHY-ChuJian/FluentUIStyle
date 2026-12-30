#include "extabanimator_p.h"

#include <QEasingCurve>
#include <QPointF>
#include <QtMath>

#include <cmath>

namespace {

const QEasingCurve &fastOutSlowInCurve()
{
    static const QEasingCurve curve = []() {
        QEasingCurve c(QEasingCurve::BezierSpline);
        c.addCubicBezierSegment(QPointF(0.2, 0.0), QPointF(0.0, 1.0), QPointF(1.0, 1.0));
        return c;
    }();
    return curve;
}

} // namespace

void ExTabAnimatedValue::snapTo(qreal value)
{
    current = value;
    start = value;
    target = value;
    active = false;
}

void ExTabAnimatedValue::animateTo(qreal value, qint64 nowMs, int durMs, Curve c)
{
    if (durMs <= 0) {
        snapTo(value);
        return;
    }

    // 目标未变时不重启已有过渡
    if (mode == Mode::Tween && qAbs(target - value) < 0.001) {
        if (!active && qAbs(current - value) >= 0.001) {
            start = current;
            startTimeMs = nowMs;
            durationMs = durMs;
            curve = c;
            active = true;
        }
        return;
    }

    if (qAbs(current - value) < 0.001) {
        snapTo(value);
        return;
    }

    mode = Mode::Tween;
    start = current;
    target = value;
    startTimeMs = nowMs;
    durationMs = durMs;
    curve = c;
    active = true;
}

void ExTabAnimatedValue::smoothDampTo(qreal value, qint64 nowMs, qreal dampTauMs)
{
    if (dampTauMs <= 0.0) {
        snapTo(value);
        return;
    }

    target = value;
    tauMs = dampTauMs;

    if (qAbs(target - current) < 0.25) {
        snapTo(value);
        return;
    }

    if (!active || mode != Mode::SmoothDamp) {
        mode = Mode::SmoothDamp;
        lastStepTimeMs = nowMs;
        active = true;
    }
}

bool ExTabAnimatedValue::step(qint64 nowMs)
{
    if (!active)
        return false;

    if (mode == Mode::SmoothDamp) {
        const qreal dt = qBound<qreal>(1.0, static_cast<qreal>(nowMs - lastStepTimeMs), 50.0);
        lastStepTimeMs = nowMs;
        const qreal factor = 1.0 - std::exp(-dt / tauMs);
        current += (target - current) * factor;
        if (qAbs(target - current) < 0.25) {
            current = target;
            start = target;
            active = false;
            return false;
        }
        return true;
    }

    const qint64 elapsed = nowMs - startTimeMs;
    if (elapsed >= durationMs) {
        current = target;
        start = target;
        active = false;
        return false;
    }

    const qreal u = qBound<qreal>(0.0, static_cast<qreal>(elapsed) / static_cast<qreal>(durationMs), 1.0);
    const qreal eased = (curve == Curve::FastOutSlowIn) ? easeFastOutSlowIn(u) : u;
    current = start + (target - start) * eased;
    return true;
}

qreal ExTabAnimatedValue::easeFastOutSlowIn(qreal t)
{
    return fastOutSlowInCurve().valueForProgress(qBound<qreal>(0.0, t, 1.0));
}
