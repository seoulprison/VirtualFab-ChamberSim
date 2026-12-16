#include "chamber/Version.h"

#include <gtest/gtest.h>

// 뼈대 확인용: 제어 코어가 빌드·링크되고 테스트가 CI에서 돈다는 것만 보장한다.
// 열 모델·PID 테스트가 생기면 이 테스트는 지워도 된다.
TEST(Skeleton, CoreLinks)
{
    EXPECT_FALSE(chamber::Version().empty());
}
