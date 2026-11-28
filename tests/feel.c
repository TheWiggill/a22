/* The chord loop's feel: CHORDS' FEEL subpage, STYLE and HUMAN on the loop, HUMAN on pads, SUGGEST. On the core
 * alone. Run by tests/run_tests.sh.
 *
 *   feel_page    FEEL: STYLE, HUMAN and SUGGEST, kept in the saved state's spare bytes; its body drawn by the style
 */
#include "loop_harness.h"

static void feel_page(void)
{
    uint32_t block;
    fresh();
    hold(H1_BTN_ARP);
    h1_encoder(H1_ENC_SELECT, -1); go(60);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "4 FEEL") && col_is(H1_ENC_K1, "STYLE", "BLOCK") &&
          col_is(H1_ENC_K2, "HUMAN", "0") && col_is(H1_ENC_K3, "SUGGEST", "OFF"), "FEEL: STYLE BLOCK, HUMAN 0, SUGGEST OFF");
    block = drawn(6, 45, 228, 130);
    h1_encoder(H1_ENC_K1, 1); go(60);
    CHECK(col_is(H1_ENC_K1, "STYLE", "PULSE") && st.spare[3] == 1, "K1: PULSE");
    h1_encoder(H1_ENC_K1, 5); go(60);
    CHECK(col_is(H1_ENC_K1, "STYLE", "OFFBEAT") && st.spare[3] == 3, "OFFBEAT is the last");
    CHECK(drawn(6, 45, 228, 130) != block, "the body drawn by the style");
    h1_encoder(H1_ENC_K2, 1); go(60);
    {
        char v[8];
        snprintf(v, sizeof v, "%d", st.spare[4]);
        CHECK(st.spare[4] > 0 && col_is(H1_ENC_K2, "HUMAN", v), "K2: HUMAN up");
    }
    st.spare[4] = 40; go(60);
    CHECK(col_is(H1_ENC_K2, "HUMAN", "40"), "HUMAN 40");
    h1_encoder(H1_ENC_K3, 1); go(60);
    CHECK(col_is(H1_ENC_K3, "SUGGEST", "ON") && st.spare[5] == 1, "K3: SUGGEST ON");
    h1_encoder(H1_ENC_SELECT, 1); go(60);
    CHECK(col_is(H1_ENC_SELECT, "SUBPAGE", "1 PADS"), "and round to PADS");
}

int main(void)
{
    feel_page();
    printf("feel: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
