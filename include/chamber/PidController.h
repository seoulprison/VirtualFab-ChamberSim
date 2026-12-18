#pragma once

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
		explicit PidController(const PidGains& gains);
		double Update(double setpoint, double measured, double dt);
		void Reset();

	private:
		PidGains gains_;
		double integral_ = 0.0;
	};
}