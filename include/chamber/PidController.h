#pragma once

#include <limits>

namespace chamber
{
	struct PidGains
	{
		double kp;
		double ki;
	};

	class PidController
	{
	public:
		explicit PidController(const PidGains& gains,
			double outputMin = -std::numeric_limits<double>::infinity(),
			double outputMax = std::numeric_limits<double>::infinity());
		double Update(double setpoint, double measured, double dt);
		void Reset();

	private:
		PidGains gains_;
		double outputMin_;
		double outputMax_;
		double integral_ = 0.0;
	};
}