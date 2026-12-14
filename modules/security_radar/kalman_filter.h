#ifndef KALMAN_FILTER_H
#define KALMAN_FILTER_H

/**
 * @brief 一维卡尔曼滤波器（用于 HC-SR04 超声波测距数据平滑与异常尖峰抑制）
 */
class KalmanFilter1D
{
public:
    KalmanFilter1D(float q = 0.08f, float r = 2.4f);

    void reset(float initialValue = 0.0f);
    float update(float measurement);
    float value() const { return m_x; }
    bool isInitialized() const { return m_initialized; }

private:
    float m_q;           // 过程噪声协方差 Q
    float m_r;           // 测量噪声协方差 R
    float m_x;           // 后验状态估计值
    float m_p;           // 后验估计误差协方差 P
    bool m_initialized;
};

#endif // KALMAN_FILTER_H
