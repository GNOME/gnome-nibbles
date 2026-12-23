/*
 * This file is part of GNOME Nibbles.
 *
 * Copyright (C) 2026 Ben Corby
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of either:
 *  - The GNU General Public License version 3.
 *  - The MIT License.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * For the GNU General Public License, see: https://www.gnu.org/licenses
 * For the MIT License, see: https://opensource.org/licenses/MIT
 *
 * Algorithm based on:
 * "LXM: Better Splittable Pseudorandom Number Generators (and Almost as Fast)"
 *
 * If you improve this code make sure to run it against
 * TestU01 BigCrush test suite, BigCrush_TestU01.cpp.
 */

#include <iostream>
#include <cstdint>
#include <bit>
#include <mutex>
#include <format>
#include <string>
#include <cassert>

/*
	install TestU01 BigCrush test suite
	apt-get install libtestu01-0-dev

	compile with:
	clang++ -O3 -std=gnu++23 BigCrush_TestU01.cpp -o /tmp/test -ltestu01

	run with:
	/tmp/test > BigCrush_TestU01_results.txt
*/

/* Bring in the TestU01 library headers (written in C). */
extern "C"
{
	#include <testu01/bbattery.h>
}

#include "src/system_integer.h"
#include "src/pseudo_random.h"

/* Pseudorandom Number Generator */
LXM_GENERATION_ALGORITHM gen(/*static_cast<uint128>(1)<<127*/1, 1, 0, 0);

/* Cache system to extract and serve 32 bits at a time from our 128-bit function. */
uint32_t get_32_bits()
{
	static uint128 current_128 = 0;
	static int available_bits = 0; /* 4 to 0 */

	if (available_bits == 0)
	{
		current_128 = gen.next128();
		available_bits = 4; /* 4 chunks of 32-bits inside 128-bits */
	}

	/* Grab the lowest 32 bits */
	uint32_t chunk = static_cast<uint32_t>(current_128 & 0xFFFFFFFF);
	
	/* Shift down for next request */
	current_128 >>= 32;
	available_bits--;

	return chunk;
}

int main()
{
	std::cout << "Starting TestU01 BigCrush suite on LXM Generator..." << std::endl;
	std::cout << "This process will take several hours to complete." << std::endl;

	unif01_Gen* testu01_wrapper = unif01_CreateExternGenBits("LXM_128_Test", get_32_bits);

	/* call BigCrush (runs 106 intensive statistical tests) */
	bbattery_BigCrush(testu01_wrapper);

	unif01_DeleteExternGenBits(testu01_wrapper);
	return 0;
}
