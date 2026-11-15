// Heterogeneous-orchestrator smoke test: proves the planner -> coder -> ctest handoff works.
// It asserts arithmetic only, so it must never be flaky, never need a display, and never
// touch the player profile.

#include <catch2/catch_all.hpp>

TEST_CASE("hetero smoke: 2+2==4")
{
    REQUIRE(2 + 2 == 4);
}
