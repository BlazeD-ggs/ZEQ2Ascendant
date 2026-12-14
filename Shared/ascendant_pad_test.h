#ifndef ASCENDANT_PAD_TEST_H
#define ASCENDANT_PAD_TEST_H
#define ASC_PAD_TEST_DURATION 25000
/* UI and engine use the same millisecond clock. Unsigned subtraction also
 * makes the short diagnostic interval safe across clock rollover. */
static int Asc_PadTestRemaining(int deadline,int now) {
    unsigned int left=(unsigned int)deadline-(unsigned int)now;
    return deadline && left>0 && left<=ASC_PAD_TEST_DURATION ? (int)left : 0;
}
#endif
