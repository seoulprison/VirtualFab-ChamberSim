#include "chamber/PidController.h"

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

	PidController::PidController(const PidGains& gains) : gains_(gains)
	{
		RequireNonNegative(gains_.kp, "kp");
		RequireNonNegative(gains_.ki, "ki");
	}

	double PidController::Update(double setpoint, double measured, double dt)
	{
		RequirePositive(dt, "dt [s]");
		const double error = setpoint - measured;

		integral_ += error * dt;
		
		return gains_.kp * error + gains_.ki * integral_;
	}

	void PidController::Reset()
	{
		integral_ = 0.0;
	}
}