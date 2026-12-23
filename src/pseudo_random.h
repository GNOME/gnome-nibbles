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

#pragma once

#include <mutex>
#include <sstream>
#include <thread>
#include <unistd.h>
#include <vector>
#include <bit>

class FIXED_INCREMENT_SET
{
	private:
		std::vector<uint128> a;/* could also be std::list, which may improve a.erase() performance */
		mutable std::mutex mutex;
	public:
		bool add(const uint128 fixed_increment)
		{
			std::lock_guard<std::mutex> lock(mutex);
			auto it = std::find(a.begin(), a.end(), fixed_increment);
			if(it != a.end())
				return false;
			a.emplace_back(fixed_increment);
			return true;
		}
		void remove(const uint128 fixed_increment)
		{
			std::lock_guard<std::mutex> lock(mutex);
			auto it = std::find(a.begin(), a.end(), fixed_increment);
			if(it != a.end())
				a.erase(it);
		}
};

class LXM_GENERATION_ALGORITHM
{
private:
	static constexpr uint128 m = static_cast<uint128>(0x101ca280a6) << 32 | 0x65d;/* fixed multiplier */
/*	========================================
	128-bit LCG spectral analysis
	========================================
	Modulus:    2^128
	Multiplier: 101ca280a60000065d
	Increment:  1
	Dimensions: 2 through 32
	SVP engine: fplll, MPFR, 256-bit precision

	Dimension squared Euclidean norm Shortest vector Normalized ratio 
	--------- --------------- ---------------------- ----------------
	2         3.6938128561909057e+38 1.921929462e+19 0.96957844233058
	3         4.0330387058130864e+25 6.350620998e+12 0.81039743172504
	4         1.5039656765663609e+19 3.878099633e+09 0.75927925641128
	5         1.9656853669271440e+15 4.433605000e+07 0.70807628376282
	6         5.9943106462820000e+12 2.448328000e+06 0.71802821724200
	7         8.8931002800000000e+10 2.982130000e+05 0.69337034573778
	8         4.6100272320000000e+09 6.789700000e+04 0.73258101077611
	9         3.7456809400000000e+08 1.935300000e+04 0.71600788485848
	10        5.2117366000000000e+07 7.219000000e+03 0.70555547219854
	11        1.1282156000000000e+07 3.358000000e+03 0.76793695036353
	12        3.0775500000000000e+06 1.754000000e+03 0.71005713183218
	13        9.7439200000000000e+05 9.870000000e+02 0.69856976999047
	14        4.3804400000000000e+05 6.610000000e+02 0.74121777543100
	15        1.7376600000000000e+05 4.160000000e+02 0.69116704490369
	16        9.4330000000000000e+04 3.070000000e+02 0.71305975069688
	17        5.2452000000000000e+04 2.290000000e+02 0.72955375078643
	18        2.9666000000000000e+04 1.720000000e+02 0.71988933292489
	19        1.8408000000000000e+04 1.350000000e+02 0.71906001086154
	20        1.2072000000000000e+04 1.090000000e+02 0.71607580792870
	21        8.1520000000000000e+03 9.000000000e+01 0.71482530552347
	22        5.3340000000000000e+03 7.300000000e+01 0.68449845989407
	23        4.1920000000000000e+03 6.400000000e+01 0.69653170911153
	24        3.1720000000000000e+03 5.600000000e+01 0.69448796023609
	25        2.3820000000000000e+03 4.800000000e+01 0.69977472473554
	26        1.8040000000000000e+03 4.200000000e+01 0.70696980945884
	27        1.5520000000000000e+03 3.900000000e+01 0.74432918650033
	28        1.1200000000000000e+03 3.300000000e+01 0.70410238033067
	29        9.7800000000000000e+02 3.100000000e+01 0.73593211068061
	30        8.0400000000000000e+02 2.800000000e+01 0.72733315912494
	31        6.9000000000000000e+02 2.600000000e+01 0.73472607568333
	32        5.9000000000000000e+02 2.400000000e+01 0.72823763070843

	minimum normalized ratio: 0.684498459894071
	weighted average of normalized ratios(2-8): 0.836417508935092
	weighted average of normalized ratios(2-32): 0.793929441426670

	Notes:
	1. The vector search is performed by fplll.
	2. The normalized ratios are based on reference Hermite constants(lower bound).
	3. Weighting for ratios average(mean) is the reciprocal of the dimension minus 1.
	4. Shortest vector is calculated by an exhaustive Kannan–Fincke–Pohst enumeration.
	5. The increment affects period properties, not this dual-lattice basis. */

	const uint128 a;/* fixed increment, must be odd and each instance should have a different value */
	uint128 s;/* LCG state */
	uint64_t x[4];/* XBG states */
public:
	uint128 next128()
	{
		/* 128 bit combining operation */
		uint128 z = s + (static_cast<uint128>(x[0]) | (static_cast<uint128>(x[1])<<64));

		/* 128 bit mixing function */
		z = (z ^ (z >> 64)) * 0xd2b74407b1ce6e93;
		z = (z ^ (z >> 64)) * 0xd2b74407b1ce6e93;
		z = z ^ (z >> 64);

		/* update the LCG subgenerator */
		s = (m * s) + a;

		/* update the XBG subgenerator */
		uint64_t q0 = x[0];
		uint64_t q1 = x[1];
		uint64_t q2 = x[2];
		uint64_t q3 = x[3];
		uint64_t t = q1 << 17;
		q2 ^= q0; q3 ^= q1; q1 ^= q2; q0 ^= q3; q2 ^= t;
		q3 = std::rotl(q3, 45);
		x[0] = q0; x[1] = q1; x[2] = q2; x[3] = q3;

		return z;
	}

	static uint128 add_remove_fixed_increment(const uint128 fixed_increment, bool remove = false)
	{
		static FIXED_INCREMENT_SET fixed_increments;
		if(remove)
		{
			fixed_increments.remove(fixed_increment);
			return 0;
		}
		else
		{
			/* ensure every fixed increment is unique */
			uint128 a;
			for(a=fixed_increment | 0x1 /* a must be odd */; !fixed_increments.add(a); a+=2);
			return a;
		}
	}

	LXM_GENERATION_ALGORITHM(uint128 fixed_increment, uint128 lcg_seed, uint128 xbg_seed_A, uint128 xbg_seed_B) :
		a(add_remove_fixed_increment(fixed_increment))
	{
		init(lcg_seed, xbg_seed_A, xbg_seed_B);
	}

	~LXM_GENERATION_ALGORITHM()
	{
		add_remove_fixed_increment(a, true);
	}

	auto operator()()
	{
		return next128();
	}

	/* LXM implementation of splitting */
	LXM_GENERATION_ALGORITHM split()
	{
#if defined(TESTS)
		return LXM_GENERATION_ALGORITHM(
			1,
			1,
			0,
			0);
#else
		/* generate fresh random states for the child */
		return LXM_GENERATION_ALGORITHM(
			next128(),
			next128(),
			next128(),
			next128());
#endif
	}
	/* the constructor will ensure the fixed_increment is unique and valid */
	LXM_GENERATION_ALGORITHM split(uint128 fixed_increment)
	{
		/* generate fresh random states for the child */
		return LXM_GENERATION_ALGORITHM(
			fixed_increment,
			next128(),
			next128(),
			next128());
	}
private:
	void init(uint128 lcg_seed, uint128 xbg_seed_A, uint128 xbg_seed_B)
	{
		/*
		std::string fixed_multiplier_str = std::format("{:016x}", static_cast<uint64_t>(m>>64)) +
			std::format("{:016x}", static_cast<uint64_t>(m));
		std::string fixed_increment_str = std::format("{:016x}", static_cast<uint64_t>(a>>64)) +
			std::format("{:016x}", static_cast<uint64_t>(a));
		std::string lcg_seed_str = std::format("{:016x}", static_cast<uint64_t>(lcg_seed>>64)) +
			std::format("{:016x}", static_cast<uint64_t>(lcg_seed));
		std::string xbg_seed_A_str = std::format("{:016x}", static_cast<uint64_t>(xbg_seed_A>>64)) +
			std::format("{:016x}", static_cast<uint64_t>(xbg_seed_A));
		std::string xbg_seed_B_str = std::format("{:016x}", static_cast<uint64_t>(xbg_seed_B>>64)) +
			std::format("{:016x}", static_cast<uint64_t>(xbg_seed_B));
		std::cout << fixed_multiplier_str << ": " << fixed_increment_str << ", " << lcg_seed_str << ", " << xbg_seed_A_str << ", " << xbg_seed_B_str << "\n";
		*/
		s = lcg_seed;
		if(xbg_seed_A==0 && xbg_seed_B==0)
		{
			/* both xbg seeds can not be zero otherwise we get stuck on zero */
			x[0] = static_cast<uint64_t>(lcg_seed);
			x[1] = static_cast<uint64_t>(lcg_seed >> 64);
			x[2] = static_cast<uint64_t>(a); /* a is never zero as it is always odd */
			x[3] = static_cast<uint64_t>(a >> 64);
		}
		else
		{
			x[0] = static_cast<uint64_t>(xbg_seed_A); /* low part */
			x[1] = static_cast<uint64_t>(xbg_seed_A >> 64); /* hi part */
			x[2] = static_cast<uint64_t>(xbg_seed_B); /* low part */
			x[3] = static_cast<uint64_t>(xbg_seed_B >> 64); /* hi part */
		}
	}
public:
	/* This should only be called once to create the initial LXM_GENERATION_ALGORITHM object,
       from then on always use split(). */
	static LXM_GENERATION_ALGORITHM initilise_seed()
	{
		/* fixed increment */
		/* If each instance of this object is in a different thread the thread
		   id could be used for every fixed increment by passing it into split(). */
		std::stringstream ss;
		ss << std::this_thread::get_id(); /* thread id, low entropy source */
		uint64_t thread_id = std::stoull(ss.str(), nullptr, 0);
		uint128 fixed_increment = std::byteswap(thread_id); /* byte swap to move the higher entropy bits to the top */
		fixed_increment <<= 64;

		/* lcg seed */
		uint128 process_id = getpid(); /* lower entropy than the xbg seeds */

		/* xbg seeds */
		auto now = std::chrono::steady_clock::now();
		auto duration_since_boot = now.time_since_epoch();
		uint128 nanoseconds_since_boot = std::chrono::duration_cast<std::chrono::nanoseconds>(duration_since_boot).count();
		auto p = std::make_unique<uint8_t>();
		uint8_t *raw_ptr = p.get();

		return LXM_GENERATION_ALGORITHM(fixed_increment,
			process_id<<64,
			nanoseconds_since_boot<<72,/*random data from the clock*/
			static_cast<uint128>(reinterpret_cast<std::uintptr_t>(&now))/* 64 or 32 bits of random data from the stack pointer */ | 
				(static_cast<uint128>(reinterpret_cast<std::uintptr_t>(raw_ptr))<<64)/* 64 or 32 bits of random data from the heap pointer */);
	}
};
