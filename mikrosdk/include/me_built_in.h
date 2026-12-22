/*
 * mikroSDK 2.0 me_built_in.h for Zephyr: the byte/word access macros NECTO's GCC core
 * packages provide (Lo, Hi, LoWord, ...), used by conversions.c and some Click libraries.
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef __built_in_h
#define __built_in_h

#include <stdint.h>

/* 8-bit parts */
#define Lo(param)      ((uint8_t *)&(param))[0]
#define Hi(param)      ((uint8_t *)&(param))[1]
#define Higher(param)  ((uint8_t *)&(param))[2]
#define Highest(param) ((uint8_t *)&(param))[3]

#define lo(param)      Lo(param)
#define hi(param)      Hi(param)
#define higher(param)  Higher(param)
#define highest(param) Highest(param)

/* 16-bit parts */
#define LoWord(param)      ((uint16_t *)&(param))[0]
#define HiWord(param)      ((uint16_t *)&(param))[1]
#define HigherWord(param)  ((uint16_t *)&(param))[2]
#define HighestWord(param) ((uint16_t *)&(param))[3]

#define loword(param)      LoWord(param)
#define hiword(param)      HiWord(param)
#define higherword(param)  HigherWord(param)
#define highestword(param) HighestWord(param)

/* 32-bit parts */
#define LoDWord(param) ((uint32_t *)&(param))[0]
#define HiDWord(param) ((uint32_t *)&(param))[1]
#define lodword(param) LoDWord(param)
#define hidword(param) HiDWord(param)

#endif /* __built_in_h */
