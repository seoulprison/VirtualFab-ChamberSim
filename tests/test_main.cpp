#include "chamber/PidController.h"
#include "chamber/ThermalModel.h"

#include <gtest/gtest.h>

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
        double finalTemp;
        double maxTemp;
    };

    ClosedLoopResult RunClosedLoop(const chamber::PidGains& gains, double setpoint, double duration, double dt)
    {
        const chamber::ThermalParams params = MakeParams();
        chamber::ThermalModel plant(params, params.ambient);
        chamber::PidController controller(gains, 0.0, plant.MaxPower());

        double maxTemp = plant.Temperature();
        for (long i = 0; i < std::lround(duration / dt); ++i)
        {
            const double power = controller.Update(setpoint, plant.Temperature(), dt);
            plant.Step(power, dt);
            maxTemp = std::max(maxTemp, plant.Temperature());
        }
        return { plant.Temperature(), maxTemp };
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