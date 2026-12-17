// 레시피 실행 → 온도 기록 → 확산 계산 (Virtual Fab #1 + #2 연결)
//
// 지금은 뼈대 단계: ChamberCore와 DiffusionCore(v1.0.0)가 함께 링크되는지만 확인한다.
// 9일차에 챔버가 따라간 온도 곡선으로 확산계수를 바꿔 가며 계산하는 코드가 들어온다.

#include "chamber/ThermalModel.h"
#include "diffusion/Diffusion1D.h"

#include <iostream>

int main()
{
    // ChamberCore 연결 확인: 테스트와 같은 파라미터로 시간 상수 출력
    const chamber::ThermalModel chamberModel(
        chamber::ThermalParams{ .heatCapacity = 5000.0, .lossCoeff = 10.0,
                                .ambient = 25.0, .maxPower = 15000.0 },
        25.0);

    // DiffusionCore 연결 확인 (기존 그대로)
    diffusion::Diffusion1D rod(11);
    rod.SetBoundary(1.0, 0.0);
    for (int step = 0; step < 10; ++step)
    {
        rod.Step(0.4);
    }

    std::cout << "ChamberCore linked: tau = " << chamberModel.TimeConstant() << " s\n";
    std::cout << "DiffusionCore linked: C[1] = " << rod.GetValues()[1] << '\n';
    return 0;
}
