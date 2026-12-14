#pragma once

#include <cstdint>

#define MM16_API

namespace MemoryModel16Bit
{
	namespace Far
	{
		struct Pointer
		{
			uint16_t offset;
			uint16_t segment;
		};

		MM16_API Pointer MakeSegmented(uint16_t segment, uint16_t offset);

		MM16_API Pointer Unpack(uint32_t packed);

		MM16_API uint32_t Pack(Pointer pointer);

		MM16_API uint32_t ToLinear(Pointer pointer);
	}
}
