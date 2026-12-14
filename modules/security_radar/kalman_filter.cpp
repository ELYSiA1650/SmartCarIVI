#include "kalman_filter.h"
#include <cmath>

KalmanFilter1D::KalmanFilter1D(float q, float r)
    : m_q(q)
    , m_r(r)
    , m_x(0.0f)
    , m_p(1.0f)
    , m_initialized(false)
{
}

void KalmanFilter1D::reset(float initialValue)
{
    m_x = initialValue;
    m_p = 1.0f;
    m_initialized = false;
}

float KalmanFilter1D::update(float measurement)
{
    if (!m_initialized) {
        m_x = measurement;
        m_p = 1.0f;
        m_initialized = true;
        return m_x;
    }

    // 1. 预测步
    float xPred = m_x;
    float pPred = m_p + m_q;

    // 极端野值门限保护（若单次跳变过大，增大测量噪声权重以抑制毛刺）
    float diff = std::fabs(measurement - xPred);
    float effR = (diff > 35.0f) ? (m_r * 6.0f) : m_r;

    // 2. 更新步：计算卡尔曼增益 K
    float k = pPred / (pPred + effR);
    m_x = xPred + k * (measurement - xPred);
    m_p = (1.0f - k) * pPred;

    return m_x;
}
