#include "chamber/Sensor.h"

#include <cmath>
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
				throw std::invalid_argument(std::string("Sensor: ") + name + " must be >= 0");
			}
		}

		void RequirePositive(double value, const char* name)
		{
			if (!(value > 0.0))
			{
				throw std::invalid_argument(std::string("Sensor: ") + name + " must be > 0");
			}
		}

		double Checked(double value, const char* name)
		{
			RequireNonNegative(value, name);
			return value;
		}
	}

	Sensor::Sensor(const SensorParams& params, double dt)
		: params_(params)
		, delaySteps_(static_cast<std::size_t>(std::lround(Checked(params.delay, "delay [s]") / dt)))
		, rng_(params.seed)
		, noise_(0.0, params.noiseStdDev > 0.0 ? params.noiseStdDev : 1.0)
	{
		RequirePositive(dt, "dt [s]");
		RequireNonNegative(params_.noiseStdDev, "noiseStdDev [degC]");
	}

	double Sensor::Sample(double trueValue)
	{
		history_.push_back(trueValue);
		if (history_.size() > delaySteps_ + 1)
		{
			history_.pop_front();
		}

		double measured = history_.front();

		if (params_.noiseStdDev > 0.0)
		{
			measured += noise_(rng_);
		}

		return measured;
	}
}