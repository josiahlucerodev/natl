#pragma once

//@begin_non_modules
//std
#include <bit>
//@end_non_modules

//own
#include "../util/basicTypes.h"
#include "../util/bits.h"
#include "stringView.h"
//@export
namespace natl {
	struct BitIndex {
	public:
		Size index = 0;

		constexpr BitIndex() = default;
		constexpr ~BitIndex() = default;
		constexpr BitIndex(const Size indexIn) : index(indexIn) {}
	};
	template<typename BitStorageType, Size bitCountT>
	struct BitArrayBase {
	public:
		constexpr static const Size bitCount = bitCountT;
		constexpr static const Size bitsPerWordCount = sizeof(BitStorageType) * 8;

		constexpr static const Size wordCount = bitCount / bitsPerWordCount + (bitCount % bitsPerWordCount != 0);

		constexpr static const Size byteCount = sizeof(BitStorageType) * wordCount;

		BitStorageType bitsArray[wordCount == 0 ? 1 : wordCount] {};

	public:
		struct reference {
			BitArrayBase* bitArrayPtr;
			Size index;

		public:
			constexpr reference() : bitArrayPtr(nullptr), index(0) {}
			constexpr reference(BitArrayBase* const bitArrayPtrIn, const Size indexIn) noexcept : bitArrayPtr(bitArrayPtrIn), index(indexIn) {}
			constexpr ~reference() = default;
			constexpr reference& operator=(const Bool value) noexcept {
				bitArrayPtr->set(index, value);
				return *this;
			}
			constexpr reference& operator=(const reference& ref) noexcept { return *this = static_cast<Bool>(ref); }
			constexpr reference& flip() noexcept {
				bitArrayPtr->flip(index);
				return *this;
			}
			constexpr Bool operator~() const noexcept { return !bitArrayPtr->test(index); }
			constexpr operator Bool() const noexcept { return bitArrayPtr->test(index); }
		};

	public:
		//constructor
		constexpr BitArrayBase() = default;
		constexpr BitArrayBase(const BitIndex bitIndex) { set(bitIndex.index); }
		constexpr BitArrayBase(const BitIndex bitIndex, const Bool value) noexcept { set(bitIndex.index, value); }
		constexpr BitArrayBase(const BitStorageType value) noexcept {
			if constexpr (wordCount != 0) {
				bitsArray[0] = value;
				trimPadding();
			}
		}
		constexpr BitArrayBase(const StringView value) noexcept {
			for (Size i = 0; i < bitCount && i < value.size(); i++) {
				set(i, value[i] == '1');
			}
		}
		//destructor
		constexpr ~BitArrayBase() = default;
		//util
		constexpr BitArrayBase& self() noexcept { return *this; }
		constexpr const BitArrayBase& self() const noexcept { return *this; }
		constexpr static BitStorageType fullWordMask() noexcept { return static_cast<BitStorageType>(~BitStorageType {0}); }
		constexpr static BitStorageType lastWordMask() noexcept {
			if constexpr (bitCount % bitsPerWordCount == 0) {
				return fullWordMask();
			} else {
				return static_cast<BitStorageType>(fullWordMask() >> (bitsPerWordCount - bitCount % bitsPerWordCount));
			}
		}
		constexpr void trimPadding() noexcept {
			if constexpr (wordCount != 0) {
				bitsArray[wordCount - 1] &= lastWordMask();
			}
		}
		//size
		constexpr static Size size() noexcept { return bitCount; }
		constexpr static Size bitSize() noexcept { return bitCount; }
		constexpr static Size byteSize() noexcept { return byteCount; }
		//modifiers
		constexpr BitArrayBase& set() noexcept {
			for (Size i = 0; i < wordCount; i++) {
				bitsArray[i] = fullWordMask();
			}
			trimPadding();
			return self();
		}
		constexpr BitStorageType& atWord(const Size index) noexcept { return bitsArray[index / bitsPerWordCount]; }
		constexpr const BitStorageType& atWord(const Size index) const noexcept { return bitsArray[index / bitsPerWordCount]; }
		constexpr BitArrayBase& set(const Size index, Bool value = true) noexcept {
			BitStorageType& word = atWord(index);

			const BitStorageType bitMask = static_cast<BitStorageType>(BitStorageType {1} << (index % bitsPerWordCount));

			if (value) {
				word |= bitMask;
			} else {
				word &= static_cast<BitStorageType>(~bitMask);
			}

			return self();
		}
		constexpr BitArrayBase& reset() noexcept {
			for (Size i = 0; i < wordCount; i++) {
				bitsArray[i] = 0;
			}
			return self();
		}
		constexpr BitArrayBase& reset(const Size index) noexcept { return set(index, false); }
		constexpr BitArrayBase& flip() noexcept {
			for (Size i = 0; i < wordCount; i++) {
				bitsArray[i] = static_cast<BitStorageType>(~bitsArray[i]);
			}
			trimPadding();
			return self();
		}
		constexpr BitArrayBase& flip(const Size index) noexcept {
			atWord(index) ^= static_cast<BitStorageType>(BitStorageType {1} << (index % bitsPerWordCount));

			return self();
		}
		//accessors
		constexpr Bool test(const Size index) const noexcept { return (atWord(index) & (BitStorageType {1} << (index % bitsPerWordCount))) != 0; }
		constexpr static Size endWordIndex() noexcept { return wordCount == 0 ? 0 : wordCount - 1; }
		constexpr Bool all() const noexcept {
			for (Size i = 0; i < wordCount; i++) {
				if (bitsArray[i] != (i == endWordIndex() ? lastWordMask() : fullWordMask())) {
					return false;
				}
			}
			return true;
		}
		constexpr Bool any() const noexcept {
			for (Size i = 0; i < wordCount; i++) {
				if (bitsArray[i] != 0) {
					return true;
				}
			}
			return false;
		}
		constexpr Bool none() const noexcept { return !any(); }
		constexpr Size count() const noexcept {
			Size countAccumulator = 0;

			for (Size i = 0; i < wordCount; i++) {
				countAccumulator += std::popcount(bitsArray[i]);
			}

			return countAccumulator;
		}
		constexpr reference operator[](const Size index) noexcept { return reference(this, index); }
		constexpr Bool operator[](const Size index) const noexcept { return test(index); }
		//operators
		constexpr Bool operator==(const BitArrayBase& rhs) const noexcept {
			for (Size i = 0; i < wordCount; i++) {
				if (bitsArray[i] != rhs.bitsArray[i]) {
					return false;
				}
			}
			return true;
		}
		constexpr Bool operator!=(const BitArrayBase& rhs) const noexcept { return !(*this == rhs); }
		constexpr BitArrayBase& operator&=(const BitArrayBase& other) noexcept {
			for (Size i = 0; i < wordCount; i++) {
				bitsArray[i] &= other.bitsArray[i];
			}
			return self();
		}
		constexpr BitArrayBase& operator|=(const BitArrayBase& other) noexcept {
			for (Size i = 0; i < wordCount; i++) {
				bitsArray[i] |= other.bitsArray[i];
			}
			return self();
		}
		constexpr BitArrayBase& operator^=(const BitArrayBase& other) noexcept {
			for (Size i = 0; i < wordCount; i++) {
				bitsArray[i] ^= other.bitsArray[i];
			}
			return self();
		}
		constexpr BitArrayBase operator~() const noexcept {
			BitArrayBase temp = self();
			temp.flip();
			return temp;
		}
		constexpr BitArrayBase operator&(const BitArrayBase& rhs) const noexcept {
			BitArrayBase temp = self();
			temp &= rhs;
			return temp;
		}
		constexpr BitArrayBase operator|(const BitArrayBase& rhs) const noexcept {
			BitArrayBase temp = self();
			temp |= rhs;
			return temp;
		}
		constexpr BitArrayBase operator^(const BitArrayBase& rhs) const noexcept {
			BitArrayBase temp = self();
			temp ^= rhs;
			return temp;
		}
		constexpr operator Bool() const noexcept { return any(); }
	};
	template<Size bitCount>
	using BitArray = BitArrayBase<ui32, bitCount>;

} //namespace natl
