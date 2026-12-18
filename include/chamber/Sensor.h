#pragma once

#include <cstdint>
#include <deque>
#include <random>

namespace chamber
{
	struct SensorParams
	{
		double delay = 0.0; //[s]
		double noiseStdDev = 0.0; // [degC]
		std::uint32_t seed = 0;
	};

	class Sensor
	{
	public:
		Sensor(const SensorParams& params, double dt);

		double Sample(double trueValue);

	private:
		SensorParams params_;
		std::size_t delaySteps_;
		std::deque<double> history_;
		std::mt19937 rng_;
		std::normal_distribution<double> noise_;
	};
}