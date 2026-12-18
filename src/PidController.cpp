#include "chamber/PidController.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace chamber
{
	namespace
	{
		void RequireNonNegative(double value, const char* name)
		{
			if (!(value >= 0.0))
			{
				throw std::invalid_argument(std::string("PidController: ") + name + " must be >= 0");
			}
		}

		void RequirePositive(double value, const char* name)
		{
			if (!(value > 0.0))
			{
				throw std::invalid_argument(std::string("PidController: ") + name + " must be > 0");
			}
		}
	}

	PidController::PidController(const PidGains& gains, double outputMin, double outputMax)
		: gains_(gains)
		, outputMin_(outputMin)
		, outputMax_(outputMax)
	{
		RequireNonNegative(gains_.kp, "kp");
		RequireNonNegative(gains_.ki, "ki");
		RequireNonNegative(gains_.kd, "kd");

		if (!(outputMin_ < outputMax_))
		{
			throw std::invalid_argument("PidController: outputMin must be < outputMax");
		}
	}

	double PidController::Update(double setpoint, double measured, double dt)
	{
		RequirePositive(dt, "dt [s]");
		const double error = setpoint - measured;

		const double derivative = hasPrevMeasured_ ? -(measured - prevMeasured_) / dt : 0.0;
		prevMeasured_ = measured;
		hasPrevMeasured_ = true;

		const double candidateIntegral = integral_ + error * dt;
		const double unclamped = gains_.kp * error + gains_.ki * candidateIntegral
		                       + gains_.kd * derivative;

		const bool pushingAboveMax = (unclamped > outputMax_) && (error > 0.0);
		const bool pushingBelowMin = (unclamped < outputMin_) && (error < 0.0);

		if (!pushingAboveMax && !pushingBelowMin)
		{
			integral_ = candidateIntegral;
		}

		const double output = gains_.kp * error + gains_.ki * integral_
		                    + gains_.kd * derivative;
		return std::clamp(output, outputMin_, outputMax_);
	}

	void PidController::Reset()
	{
		integral_ = 0.0;
		hasPrevMeasured_ = false;
	}
}