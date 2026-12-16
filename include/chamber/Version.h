#pragma once
#include <string_view>

namespace chamber
{

/// 제어 코어 버전 문자열
///
/// 뼈대 단계에서 ChamberCore 라이브러리가 빌드·링크되는지 확인하는 용도.
/// 열 모델 등 실제 코드가 들어오면 이 파일은 그대로 두거나 지워도 된다.
std::string_view Version();

} // namespace chamber
