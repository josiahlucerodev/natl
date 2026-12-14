//@interface
#include "allocator.h"

//@begin_non_modules
//own
#include "../util/compilerDependent.h"

//system
#ifdef NATL_WINDOWS_PLATFORM
#define NOMINMAX
#include <Windows.h>
#endif // NATL_WINDOWS_PLATFORM

//std
#include <memory>
//@end_non_modules

//own
#include "executionSession.h"
namespace natl {
#if defined(NATL_WINDOWS_PLATFORM)
	Byte* stdAlignedAllocate(Size size, Size alignment) noexcept {
		return reinterpret_cast<Byte*>(_aligned_malloc(size, alignment));
	}
	void stdAlignedDeallocate(Byte* ptr) noexcept {
		_aligned_free(ptr);
	}
#else
	static_assert(false, "natl alignedAllocate not implemented for platform");
#endif

	thread_local TopTrackedAllocator standardAllocatorTrackerTop {};
	Bool isStandardAllocatorTrackingEnabled() noexcept {
		return standardAllocatorTrackerTop.getTrackedAllocator() != nullptr;
	}
	Bool enableStadardAllocatorTracking() noexcept {
		if (isStandardAllocatorTrackingEnabled()) {
			return true;
		}

		ObserverPtr<GlobalTracker> allocationGlobalTracker(getAllocationGlobalTracker().get());
		natl::TrackAllocatorResult result = trackAllocator(
			allocationGlobalTracker,
			[](void* ptr, const Size size) -> void { UntrackedStandardAllocator<Byte>::deallocate(reinterpret_cast<Byte*>(ptr), size); },
			&standardAllocatorTrackerTop);
		return not result.hasError();
	}
	namespace impl {
		void standardAllocatorTrack(void* ptr, const Size size) noexcept {
			if (isStandardAllocatorTrackingEnabled()) {
				trackAllocation(makeObserver(standardAllocatorTrackerTop.getTrackedAllocator().get()), ptr, size);
			}
		}
		void standardAllocatorUntrack(void* ptr, const Size size) noexcept {
			if (isStandardAllocatorTrackingEnabled()) {
				untrackAllocation(makeObserver(standardAllocatorTrackerTop.getTrackedAllocator().get()), ptr, size);
			}
		}
	} //namespace impl
} //namespace natl
