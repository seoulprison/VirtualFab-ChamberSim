#include "chamber/ThermalModel.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace chamber
{
	namespace
	{
		void RequirePositive(double value, const char* name)
		{
			if (!(value > 0.0))
			{
				throw std::invalid_argument(std::string("ThermalModel: ") + name + " must be > 0");
			}
		}
	}

	ThermalModel::ThermalModel(const ThermalParams& params, double initialTemp)
		: params_(params)
		, temperature_(initialTemp)
	{
		RequirePositive(params_.heatCapacity, "heatCapacity [J/K]");
		RequirePositive(params_.lossCoeff, "lossCoeff [W/K]");
		RequirePositive(params_.maxPower, "maxPower [W]");
	}

	double ThermalModel::Temperature() const
	{
		return temperature_;
	}

	double ThermalModel::TimeConstant() const
	{
		return params_.heatCapacity / params_.lossCoeff;
	}

	double ThermalModel::SteadyState(double power) const
	{
		const double p = std::clamp(power, 0.0, params_.maxPower);
		return params_.ambient + p / params_.lossCoeff;
	}

	double ThermalModel::MaxPower() const
	{
		return params_.maxPower;
	}

	void ThermalModel::Step(double heaterPower, double dt)
	{
		RequirePositive(dt, "dt [s]");

		const double power = std::clamp(heaterPower, 0.0, params_.maxPower);
		const double heatIn = power;
		const double heatOut = params_.lossCoeff * (temperature_ - params_.ambient);

		temperature_ += dt * (heatIn - heatOut) / params_.heatCapacity;
	}
}