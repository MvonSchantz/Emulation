#include "pch.h"
#include "framework.h"
#include "MemoryModel16Bit.h"

namespace MemoryModel16Bit
{
	namespace Far
	{
		Pointer MakeSegmented(uint16_t segment, uint16_t offset)
		{
			Pointer pointer;
			pointer.offset = offset;
			pointer.segment = segment;
			return pointer;
		}

		Pointer Unpack(uint32_t packed)
		{
			return MakeSegmented((uint16_t)(packed >> 16), (uint16_t)(packed & 0xffffu));
		}

		uint32_t Pack(Pointer pointer)
		{
			return ((uint32_t)pointer.segment << 16) | pointer.offset;
		}

		uint32_t ToLinear(Pointer pointer)
		{
			return (uint32_t)pointer.segment * 16u + pointer.offset;
		}
	}
}
