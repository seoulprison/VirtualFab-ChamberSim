#include "chamber/PidController.h"
#include "chamber/Sensor.h"
#include "chamber/ThermalModel.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace
{
    chamber::ThermalParams MakeParams()
    {
        return chamber::ThermalParams{
            .heatCapacity = 5000.0,  // C [J/K]
            .lossCoeff = 10.0,       // h [W/K]
            .ambient = 25.0,         // T_amb [°C]
            .maxPower = 15000.0,     // P_max [W]
        };
    }

    double Exact(double T0, double Tinf, double tau, double t)
    {
        return Tinf + (T0 - Tinf) * std::exp(-t / tau);
    }

    void RunSteps(chamber::ThermalModel& model, double power, double dt, long steps)
    {
        for (long i = 0; i < steps; ++i)
        {
            model.Step(power, dt);
        }
    }

    struct ClosedLoopResult
    {
        double finalTemp;   // 마지막 온도 [°C]
        double maxTemp;     // 도중 최고 온도 [°C] → 오버슈트 = maxTemp − setpoint
        double tailSwing;   // 마지막 1000초 동안 (최고 − 최저) [°C], 0이면 안정
    };

    // 주변 온도에서 시작해 duration [s] 동안 목표 온도를 추종시킨다
    //   제어기는 센서를 거친 측정값을 보고, 결과는 진짜 온도로 평가한다
    ClosedLoopResult RunClosedLoop(const chamber::PidGains& gains, double setpoint, double duration, double dt,
                                   const chamber::SensorParams& sensorParams = {})   // 기본값 = 완벽한 센서
    {
        const chamber::ThermalParams params = MakeParams();
        chamber::ThermalModel plant(params, params.ambient);
        chamber::PidController controller(gains, 0.0, plant.MaxPower());
        chamber::Sensor sensor(sensorParams, dt);

        const long steps     = std::lround(duration / dt);
        const long tailStart = steps - std::lround(1000.0 / dt);   // 마지막 1000초가 시작되는 걸음

        double maxTemp = plant.Temperature();
        double tailMin = std::numeric_limits<double>::infinity();
        double tailMax = -std::numeric_limits<double>::infinity();

        for (long i = 0; i < steps; ++i)
        {
            const double measured = sensor.Sample(plant.Temperature());
            const double power = controller.Update(setpoint, measured, dt);
            plant.Step(power, dt);

            maxTemp = std::max(maxTemp, plant.Temperature());
            if (i >= tailStart)
            {
                tailMin = std::min(tailMin, plant.Temperature());
                tailMax = std::max(tailMax, plant.Temperature());
            }
        }
        return { plant.Temperature(), maxTemp, tailMax - tailMin };
    }
}

TEST(ThermalModel, DecaysExponentiallyWhenHeaterOff)
{
    const chamber::ThermalParams params = MakeParams();
    const double T0 = 1000.0;
    const double dt = 0.1;

    chamber::ThermalModel model(params, T0);
    const double tau = model.TimeConstant();

    long stepsDone = 0;
    for (int k = 1; k <= 3; ++k)
    {
        const long stepsTarget = std::lround(k * tau / dt);
        RunSteps(model, 0.0, dt, stepsTarget - stepsDone);
        stepsDone = stepsTarget;

        const double t = stepsDone * dt;
        // dt = 0.1 s일 때 오일러 오차는 최대 약 0.04 °C (t = τ) → 여유를 두고 0.1 °C
        EXPECT_NEAR(model.Temperature(), Exact(T0, params.ambient, tau, t), 0.1) << "t = " << t << " s";
    }
}

TEST(ThermalModel, ConvergesToSteadyState)
{
    const chamber::ThermalParams params = MakeParams();
    const double power = 10000.0;
    const double dt = 1.0;

    chamber::ThermalModel model(params, params.ambient);
    const double tau = model.TimeConstant();

    RunSteps(model, power, dt, std::lround(15.0 * tau / dt));

    EXPECT_NEAR(model.Temperature(), model.SteadyState(power), 0.01);
}

TEST(ThermalModel, ClampsHeaterPowerToPhysicalLimits)
{
    const chamber::ThermalParams params = MakeParams();
    const double T0 = 500.0;
    const double dt = 0.1;
    const long steps = 1000;

    chamber::ThermalModel overMax(params, T0);
    chamber::ThermalModel atMax(params, T0);
    RunSteps(overMax, 2.0 * params.maxPower, dt, steps);
    RunSteps(atMax, params.maxPower, dt, steps);
    EXPECT_DOUBLE_EQ(overMax.Temperature(), atMax.Temperature());

    chamber::ThermalModel negative(params, T0);
    chamber::ThermalModel off(params, T0);
    RunSteps(negative, -5000.0, dt, steps);
    RunSteps(off, 0.0, dt, steps);
    EXPECT_DOUBLE_EQ(negative.Temperature(), off.Temperature());

    EXPECT_DOUBLE_EQ(atMax.SteadyState(2.0 * params.maxPower), atMax.SteadyState(params.maxPower));
}

TEST(ThermalModel, EulerIsFirstOrderAccurate)
{
    const chamber::ThermalParams params = MakeParams();
    const double T0 = 1000.0;

    auto errorAtTau = [&](double dt)
    {
        chamber::ThermalModel model(params, T0);
        const double tau = model.TimeConstant();
        const long steps = std::lround(tau / dt);

        RunSteps(model, 0.0, dt, steps);

        const double exact = Exact(T0, params.ambient, tau, steps * dt);
        return std::abs(model.Temperature() - exact);
    };

    const double e1 = errorAtTau(1.0);
    const double e2 = errorAtTau(0.5);
    const double e4 = errorAtTau(0.25);

    // 1차 방법이면 오차 비율이 2에 가까워야 한다 (미리 계산한 값: 2.0017, 2.0008)
    // 2차 방법처럼 동작하면 약 4, 계산 실수가 있으면 엉뚱한 값이 나온다
    EXPECT_NEAR(e1 / e2, 2.0, 0.05);
    EXPECT_NEAR(e2 / e4, 2.0, 0.05);
}

TEST(ThermalModel, RejectsNonPhysicalParameters)
{
    const double nan = std::numeric_limits<double>::quiet_NaN();

    auto params = MakeParams();
    params.heatCapacity = 0.0;
    EXPECT_THROW((void)chamber::ThermalModel(params, 25.0), std::invalid_argument);

    params = MakeParams();
    params.lossCoeff = -10.0;
    EXPECT_THROW((void)chamber::ThermalModel(params, 25.0), std::invalid_argument);

    params = MakeParams();
    params.maxPower = nan;
    EXPECT_THROW((void)chamber::ThermalModel(params, 25.0), std::invalid_argument);

    chamber::ThermalModel model(MakeParams(), 25.0);
    EXPECT_THROW(model.Step(0.0, 0.0), std::invalid_argument);
    EXPECT_THROW(model.Step(0.0, -1.0), std::invalid_argument);
}

TEST(PidController, ProportionalOnlyLeavesSteadyStateError)
{
    const chamber::ThermalParams params = MakeParams();
    const chamber::PidGains gains{ .kp = 50.0, .ki = 0.0 };
    const double setpoint = 1000.0;

    const ClosedLoopResult result = RunClosedLoop(gains, setpoint, 3000.0, 0.1);

    const double expectedError = params.lossCoeff * (setpoint - params.ambient) / (params.lossCoeff + gains.kp);   // 162.5 °C

    EXPECT_NEAR(setpoint - result.finalTemp, expectedError, 0.01);
}

TEST(PidController, IntegralEliminatesSteadyStateError)
{
    const chamber::PidGains gains{ .kp = 50.0, .ki = 0.5 };
    const double setpoint = 1000.0;

    const ClosedLoopResult result = RunClosedLoop(gains, setpoint, 6000.0, 0.1);

    EXPECT_NEAR(result.finalTemp, setpoint, 0.01);
}

TEST(PidController, ResetClearsAccumulatedIntegral)
{
    const chamber::PidGains gains{ .kp = 50.0, .ki = 0.5 };
    const double dt = 0.1;

    chamber::PidController used(gains);
    for (int i = 0; i < 1000; ++i)
    {
        used.Update(1000.0, 900.0, dt);
    }

    used.Reset();

    chamber::PidController fresh(gains);

    EXPECT_DOUBLE_EQ(used.Update(500.0, 400.0, dt), fresh.Update(500.0, 400.0, dt));
}

TEST(PidController, ValidatesGainsAndTimeStep)
{
    const double nan = std::numeric_limits<double>::quiet_NaN();

    EXPECT_THROW(chamber::PidController(chamber::PidGains{ .kp = -1.0, .ki = 0.0 }), std::invalid_argument);
    EXPECT_THROW(chamber::PidController(chamber::PidGains{ .kp = 1.0,  .ki = nan }), std::invalid_argument);

    EXPECT_NO_THROW(chamber::PidController(chamber::PidGains{ .kp = 0.0, .ki = 0.0 }));

    chamber::PidController controller(chamber::PidGains{ .kp = 1.0, .ki = 1.0 });
    EXPECT_THROW(controller.Update(100.0, 0.0, 0.0), std::invalid_argument);

    EXPECT_THROW(chamber::PidController(chamber::PidGains{ .kp = 1.0, .ki = 0.0, .kd = -1.0 }), std::invalid_argument);
}

TEST(PidController, AntiWindupLimitsOvershootAfterSaturation)
{
    const chamber::PidGains gains{ .kp = 50.0, .ki = 0.5 };
    const double setpoint = 1000.0;

    const ClosedLoopResult result = RunClosedLoop(gains, setpoint, 6000.0, 0.1);

    EXPECT_LT(result.maxTemp - setpoint, 50.0);
    EXPECT_NEAR(result.finalTemp, setpoint, 0.01);
}

TEST(PidController, DerivativeIgnoresSetpointJump)
{
    chamber::PidController controller(chamber::PidGains{ .kp = 0.0, .ki = 0.0, .kd = 100.0 });
    const double dt = 0.1;

    EXPECT_DOUBLE_EQ(controller.Update(100.0, 50.0, dt), 0.0);
    EXPECT_DOUBLE_EQ(controller.Update(500.0, 50.0, dt), 0.0);
}

TEST(PidController, DerivativeOpposesTemperatureChange)
{
    chamber::PidController controller(chamber::PidGains{ .kp = 0.0, .ki = 0.0, .kd = 100.0 });
    const double dt = 0.1;

    controller.Update(500.0, 50.0, dt);
    EXPECT_NEAR(controller.Update(500.0, 60.0, dt), -10000.0, 1e-6);
}

TEST(PidController, ResetForgetsPreviousMeasurement)
{
    chamber::PidController controller(chamber::PidGains{ .kp = 0.0, .ki = 0.0, .kd = 100.0 });
    const double dt = 0.1;

    controller.Update(1000.0, 1000.0, dt);
    controller.Reset();

    EXPECT_DOUBLE_EQ(controller.Update(500.0, 25.0, dt), 0.0);
}

TEST(Sensor, DelaysMeasurementByWholeSteps)
{
    chamber::Sensor sensor(chamber::SensorParams{ .delay = 0.3 }, 0.1);

    EXPECT_DOUBLE_EQ(sensor.Sample(1.0), 1.0);
    EXPECT_DOUBLE_EQ(sensor.Sample(2.0), 1.0);
    EXPECT_DOUBLE_EQ(sensor.Sample(3.0), 1.0);
    EXPECT_DOUBLE_EQ(sensor.Sample(4.0), 1.0);
    EXPECT_DOUBLE_EQ(sensor.Sample(5.0), 2.0);
    EXPECT_DOUBLE_EQ(sensor.Sample(6.0), 3.0);
}

TEST(Sensor, DefaultIsPerfectSensor)
{
    chamber::Sensor sensor(chamber::SensorParams{}, 0.1);

    EXPECT_DOUBLE_EQ(sensor.Sample(25.0), 25.0);
    EXPECT_DOUBLE_EQ(sensor.Sample(30.0), 30.0);
}

TEST(Sensor, RejectsInvalidParameters)
{
    EXPECT_THROW(chamber::Sensor(chamber::SensorParams{ .delay = -1.0 }, 0.1), std::invalid_argument);
    EXPECT_THROW(chamber::Sensor(chamber::SensorParams{ .noiseStdDev = -1.0 }, 0.1), std::invalid_argument);
    EXPECT_THROW(chamber::Sensor(chamber::SensorParams{}, 0.0), std::invalid_argument);
}

TEST(Sensor, SameSeedGivesSameNoise)
{
    const chamber::SensorParams params{ .noiseStdDev = 2.0, .seed = 42 };
    chamber::Sensor a(params, 0.1);
    chamber::Sensor b(params, 0.1);

    for (int i = 0; i < 100; ++i)
    {
        EXPECT_DOUBLE_EQ(a.Sample(500.0), b.Sample(500.0));
    }
}

TEST(Sensor, NoiseHasZeroMeanAndGivenStdDev)
{
    const double trueValue = 500.0;
    const double sigma = 2.0;
    const int n = 10000;
    chamber::Sensor sensor(chamber::SensorParams{ .noiseStdDev = sigma, .seed = 42 }, 0.1);

    double sum = 0.0;
    double sumSq = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double noise = sensor.Sample(trueValue) - trueValue;
        sum += noise;
        sumSq += noise * noise;
    }

    const double mean = sum / n;
    const double stdDev = std::sqrt(sumSq / n - mean * mean);

    EXPECT_NEAR(mean, 0.0, 0.1);
    EXPECT_NEAR(stdDev, sigma, 0.1);
}

// 센서 지연이 크면 센 게인의 PI 제어는 진동이 멈추지 않는다
//   제어기가 40초 전 온도를 보고 반응 → 늘 한발 늦게 가열/차단을 반복
//   미리 계산한 값: 지연 0 s → 흔들림 0 °C, 지연 40 s → 약 67.8 °C
TEST(ClosedLoop, SensorDelayCausesSustainedOscillation)
{
    const chamber::PidGains gains{ .kp = 200.0, .ki = 2.0 };

    const ClosedLoopResult noDelay = RunClosedLoop(gains, 1000.0, 8000.0, 0.1);
    const ClosedLoopResult withDelay = RunClosedLoop(gains, 1000.0, 8000.0, 0.1,
                                                     chamber::SensorParams{ .delay = 40.0 });

    EXPECT_LT(noDelay.tailSwing, 0.1);     // 지연 없음: 안정
    EXPECT_GT(withDelay.tailSwing, 30.0);  // 지연 40 s: 계속 진동
}

TEST(ClosedLoop, DerivativeDampsDelayInducedOscillation)
{
    const chamber::SensorParams delayed{ .delay = 40.0 };

    const ClosedLoopResult moderateD = RunClosedLoop(chamber::PidGains{ .kp = 200.0, .ki = 2.0, .kd = 2000.0 }, 1000.0, 8000.0, 0.1, delayed);
    const ClosedLoopResult excessiveD = RunClosedLoop(chamber::PidGains{ .kp = 200.0, .ki = 2.0, .kd = 6000.0 }, 1000.0, 8000.0, 0.1, delayed);

    EXPECT_LT(moderateD.tailSwing, 0.1);              // 적당한 D: 안정
    EXPECT_NEAR(moderateD.finalTemp, 1000.0, 0.01);   // 안정된 뒤 목표 도달 (I 항 유지)
    EXPECT_GT(excessiveD.tailSwing, 10.0);            // 과한 D: 다시 진동
}