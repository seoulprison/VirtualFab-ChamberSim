#pragma once

#include <limits>

namespace chamber
{
	struct PidGains
	{
		double kp;          // 비례 게인 [W/degC]
		double ki;          // 적분 게인 [W/(degC*s)]
		double kd = 0.0;    // 미분 게인 [W*s/degC], 생략하면 D 항을 쓰지 않음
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
		double prevMeasured_ = 0.0;
		bool hasPrevMeasured_ = false;
	};
}