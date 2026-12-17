#pragma once

namespace chamber
{
	struct ThermalParams
	{
		double heatCapacity; // C[J/K]
		double lossCoeff;   // h[W/K]
		double ambient;     // T_ambient[°C]
		double maxPower;    // P_max[W]
	};

	class ThermalModel
	{
	public:
		ThermalModel(const ThermalParams& params, double initialTemp);

		void Step(double heaterPower, double dt);
		double Temperature() const;
		double TimeConstant() const;
		double SteadyState(double power) const;
		double MaxPower() const;

	private:
		ThermalParams params_;
		double temperature_;
	};
}