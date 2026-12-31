#include "global.h"
#include "test/test.h"

bool8 Debug_TestConfigNavigation(void);

TEST("Debug Config Lab pages with L=A without selecting a row or exiting")
{
    EXPECT(Debug_TestConfigNavigation());
}
