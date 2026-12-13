//@interface
#include "executionSession.h"

//@begin_non_modules
//std
#include <setjmp.h>

//own
#include "../util/compilerDependent.h"
//@end_non_modules

//own
#include "allocator.h"
#include "iteration.h"
#include "../container/persistentHashMap.h"
#include "../container/flatHashSet.h"
#include "../container/flatHashMap.h"
#include "../container/persistentHashMap.h"

namespace natl {
	//execution session 
	struct ExecutionSession {
	public:
		using global_tracker_map = PersistentHashMap<ExecutionSessionString, GlobalTracker>;
	public:
		ExecutionSessionString name;
		global_tracker_map globalTrackerMap;
		UninitializedValue<jmp_buf> jumpBuffer;
		Option<ExecutionSessionErrorInfo> errorInfo;
	public:
		ExecutionSession(const ExecutionSessionString& nameIn) : name(nameIn), globalTrackerMap(), jumpBuffer() {}
		ExecutionSession(ExecutionSession&&) noexcept = delete;
		ExecutionSession(const ExecutionSession&) noexcept = delete;
		ExecutionSession& operator=(const ExecutionSession&) noexcept = delete;
		ExecutionSession& operator=(ExecutionSession&&) noexcept = delete;
	};

	struct ExecutionSessionStorage {
		constexpr static inline Size smallBufferSize = 16;

		struct Node {
			Array<UninitializedValue<ExecutionSession>, smallBufferSize> executionSessions;
			Node* next;
		};

		Size count;
		Node root;
		Node* head;

		ExecutionSessionStorage() : count(0), root(), head() {}
	};

	thread_local ExecutionSessionStorage executionSessionStorage;


	DynArray<GlobalTracker*, ExecutionSessionAlloc> getOrderedGlobalTrakers(ExecutionSession& executionSession) noexcept {
		DynArray<GlobalTracker*, ExecutionSessionAlloc> output;
		output.resize(executionSession.globalTrackerMap.size());
		for (auto [globalTrackerName, globalTracker] : executionSession.globalTrackerMap) {
			output[globalTracker.index] = &globalTracker;
		}
		return output;
	}

	ObserverPtr<ExecutionSession> pushExecutionSession(const ConstAsciiStringView& name) noexcept {
		ExecutionSession* currentExecutionSession = nullptr;
		if (executionSessionStorage.count == 0) {
			executionSessionStorage.head = &executionSessionStorage.root;
		} 

		if (executionSessionStorage.count != 0) {
			currentExecutionSession = executionSessionStorage.head->executionSessions[executionSessionStorage.count % ExecutionSessionStorage::smallBufferSize].valueAsPtr();
		}

		if (executionSessionStorage.count != 0 && executionSessionStorage.count % ExecutionSessionStorage::smallBufferSize == 0) {
			AllocResult<ExecutionSessionStorage::Node> newNodeAlloc = ExecutionSessionAlloc::template rebind<ExecutionSessionStorage::Node>::allocate(1);
			ExecutionSessionStorage::Node* newNode = newNodeAlloc.mPtr;
			natl::construct<ExecutionSessionStorage::Node>(newNode);
			executionSessionStorage.head->next = newNode;
			executionSessionStorage.head = newNode;
		}

		const Size nodeIndex = executionSessionStorage.count;
		executionSessionStorage.count++;
		UninitializedValue<ExecutionSession>& uExecutionSession = executionSessionStorage.head->executionSessions[nodeIndex];
		uExecutionSession.construct(name);
		ExecutionSession& executionSession = uExecutionSession.valueAsRef();

		if (currentExecutionSession) {
			executionSession.globalTrackerMap.reserve(executionSession.globalTrackerMap.size());
			Size index = 0;
			DynArray<GlobalTracker*, ExecutionSessionAlloc> orderedGlobalTrakers = getOrderedGlobalTrakers(executionSession);
			for (GlobalTracker* globalTracker : orderedGlobalTrakers) {
				if (globalTracker->localContagious) {
					auto newGlobalTracker = move(globalTracker->newFunc(makeObserver(globalTracker)));
					newGlobalTracker.index = index;
					newGlobalTracker.name = globalTracker->name;
					executionSession.globalTrackerMap.insert(globalTracker->name, move(newGlobalTracker));
					index++;
					
					if (globalTracker->top) {
						globalTracker->top->setGlobalTracker(globalTracker);
					}
				}
			}
		}

		return ObserverPtr<ExecutionSession>(&executionSession);
	}

	Bool hasExecutionSessions() noexcept {
		return executionSessionStorage.count != 0;
	}

	PopExecutionSessionError popExecutionSession(const ConstAsciiStringView& name) noexcept {
		if (!hasExecutionSessions()) {
			return PopExecutionSessionError::noExecutionSession;
		}

		UninitializedValue<ExecutionSession>& uExecutionSession = executionSessionStorage.head->executionSessions[(executionSessionStorage.count - 1) % ExecutionSessionStorage::smallBufferSize];
		ExecutionSession& executionSession = uExecutionSession.valueAsRef();
		if (executionSession.name != name) {
			return PopExecutionSessionError::wrongName;
		}

		DynArray<GlobalTracker*, ExecutionSessionAlloc> orderedGlobalTrakers = getOrderedGlobalTrakers(executionSession);
		for (GlobalTracker* globalTracker : orderedGlobalTrakers) {
			if (globalTracker) {
				globalTracker->destroyFunc(*globalTracker);
			}
		}

		uExecutionSession.deconstruct();
		executionSessionStorage.count--;

		if (executionSessionStorage.count > ExecutionSessionStorage::smallBufferSize
			&& executionSessionStorage.count % ExecutionSessionStorage::smallBufferSize) {
			ExecutionSessionAlloc::template rebind<ExecutionSessionStorage::Node>::deallocate(executionSessionStorage.head, 1);

			ExecutionSessionStorage::Node* node = &executionSessionStorage.root;
			while (node) {
				executionSessionStorage.head = node;
				if (node->next) {
					node = node->next;
				} else {
					node = nullptr;
				}
			}
		}
		
		Expect<ObserverPtr<ExecutionSession>, NoExecutionSessionError> topExecutionSessionExpect = getTopExecutionSession();
		if (topExecutionSessionExpect.hasValue()) {
			for (auto [globalTrackerName, globalTracker] : topExecutionSessionExpect.value()->globalTrackerMap) {
				if (globalTracker.top) {
					globalTracker.top.getPtr()->setGlobalTracker(&globalTracker);
					if (globalTracker.newTopFunc) {
						globalTracker.newTopFunc(globalTracker);
					}
				}
			}
		}

		return PopExecutionSessionError::none;
	}

	Expect<ObserverPtr<ExecutionSession>, NoExecutionSessionError> getTopExecutionSession() noexcept {
		if (!hasExecutionSessions()) {
			return unexpected(NoExecutionSessionError{});
		}
		const Size index = (executionSessionStorage.count - 1) % ExecutionSessionStorage::smallBufferSize;
		ExecutionSession* executionSession = executionSessionStorage.head->executionSessions[index].valueAsPtr();
		return ObserverPtr<ExecutionSession>(executionSession);
	}

	JumpBuffer& getExecutionSessionJumpBuffer(ObserverPtr<ExecutionSession> executionSession) noexcept {
		return executionSession->jumpBuffer.valueAsRef();
	}

	thread_local Bool executionSessionErrorHandlingFlag = false;
	RaiseExecutionSessionErrorFlag raiseExecutionSessionError(const ExecutionSessionErrorCode& errorCode,
		const ExecutionSessionString& errorMessage, const ExecutionSessionErrorValue& errorValue) noexcept {
		if (!hasExecutionSessions()) {
			return RaiseExecutionSessionErrorFlag::noExecutionSession;
		}

		Expect<ObserverPtr<ExecutionSession>, NoExecutionSessionError> executionSessionExpect = getTopExecutionSession();
		if (!executionSessionExpect.hasValue()) {
			return RaiseExecutionSessionErrorFlag::noExecutionSession;
		}
		ObserverPtr<ExecutionSession> executionSession = executionSessionExpect.value();
		executionSession->errorInfo = ExecutionSessionErrorInfo(errorCode, errorMessage, errorValue);
		executionSessionErrorHandlingFlag = true;
		longjmp(executionSession->jumpBuffer.value(), errorCode);
	}

	Expect<ObserverPtr<ExecutionSessionErrorInfo>, GetExecutionSessionErrorFlag> getExecutionSessionError() noexcept {
		if (!hasExecutionSessions()) {
			return unexpected(GetExecutionSessionErrorFlag::noExecutionSession);
		}

		Expect<ObserverPtr<ExecutionSession>, NoExecutionSessionError> executionSessionExpect = getTopExecutionSession();
		if (!executionSessionExpect.hasValue()) {
			return unexpected(GetExecutionSessionErrorFlag::noExecutionSession);
		}

		ObserverPtr<ExecutionSession> executionSession = executionSessionExpect.value();
		if (executionSession->errorInfo.doesNotHaveValue()) {
			return unexpected(GetExecutionSessionErrorFlag::noErrorValue);
		}

		return ObserverPtr<ExecutionSessionErrorInfo>(executionSession->errorInfo.valueAsPtr());
	}
	void executionSessionErrorHandled() noexcept {
		executionSessionErrorHandlingFlag = false;
	}
	Bool isExecutionSessionErrorHandling() noexcept {
		return executionSessionErrorHandlingFlag;
	}

	//global traker
	Expect<ObserverPtr<GlobalTracker>, RegisterGlobalTrakerError> registerGlobalTraker(const ConstAsciiStringView& name, GlobalTracker&& globalTraker) noexcept {
		if (globalTraker.newFunc.isEmpty()) {
			return unexpected(RegisterGlobalTrakerError::noNewFunc);
		}
		if (globalTraker.destroyFunc.isEmpty()) {
			return unexpected(RegisterGlobalTrakerError::noDestoryFunc);
		}

		if (!hasExecutionSessions()) {
			return unexpected(RegisterGlobalTrakerError::noExecutionSession);
		}

		Expect<ObserverPtr<ExecutionSession>, NoExecutionSessionError> executionSessionExpect = getTopExecutionSession();
		if (!executionSessionExpect.hasValue()) {
			return unexpected(RegisterGlobalTrakerError::noExecutionSession);
		}

		ObserverPtr<ExecutionSession> executionSession = executionSessionExpect.value();
		globalTraker.index = executionSession->globalTrackerMap.size();
		globalTraker.name = name;

		MapInsertResult insertResult = executionSession->globalTrackerMap.insert(name, move(globalTraker));
		if (insertResult.insertFailed()) {
			return unexpected(RegisterGlobalTrakerError::nameConflict);
		}

		GlobalTracker* globalTrackerLocation = &insertResult.iter().deref().value();
		if (globalTrackerLocation->top.hasValue()) {
			globalTrackerLocation->top.get()->setGlobalTracker(globalTrackerLocation);
		}

		return ObserverPtr<GlobalTracker>(globalTrackerLocation);
	}

	Bool hasGlobalTraker(const ConstAsciiStringView& name) noexcept {
		if (!hasExecutionSessions()) {
			return false;
		}

		Expect<ObserverPtr<ExecutionSession>, NoExecutionSessionError> executionSessionExpect = getTopExecutionSession();
		if (!executionSessionExpect.hasValue()) {
			return false;
		}

		return executionSessionExpect.value()->globalTrackerMap.contains(name);
	}

	Bool allExecutionSessionsDontHaveGlobalTraker(const ConstAsciiStringView& name) noexcept {
		if (executionSessionStorage.count == 0) {
			return true;
		}

		ExecutionSessionStorage::Node* node = &executionSessionStorage.root;
		for (const Size index : Repeat(executionSessionStorage.count)) {
			if (node->executionSessions[index % ExecutionSessionStorage::smallBufferSize].value().globalTrackerMap.contains(name)) {
				return false;
			}
			if (index != 0 && index % ExecutionSessionStorage::smallBufferSize == 0) {
				node = node->next;
			}
		}

		return true;
	}

	RegisterGlobalTrakerError registerGlobalTrakerToAll(const ConstAsciiStringView& name, GlobalTracker&& globalTraker) noexcept {
		if (globalTraker.newFunc.isEmpty()) {
			return RegisterGlobalTrakerError::noNewFunc;
		}
		if (globalTraker.destroyFunc.isEmpty()) {
			return RegisterGlobalTrakerError::noDestoryFunc;
		}

		if (!hasExecutionSessions()) {
			return RegisterGlobalTrakerError::noExecutionSession;
		}

		if (!allExecutionSessionsDontHaveGlobalTraker(name)) {
			return RegisterGlobalTrakerError::nameConflict;
		}

		ExecutionSessionStorage::Node* node = &executionSessionStorage.root;
		for (const Size index : Repeat(executionSessionStorage.count)) {
			ExecutionSession& ExecutionSession = node->executionSessions[index % ExecutionSessionStorage::smallBufferSize].valueAsRef();

			auto newGlobalTracker = move(globalTraker.newFunc(makeObserver(&globalTraker)));
			newGlobalTracker.index = ExecutionSession.globalTrackerMap.size();
			newGlobalTracker.name = name;
			ExecutionSession.globalTrackerMap.insert(name, move(newGlobalTracker));

			if (index != 0 && index % ExecutionSessionStorage::smallBufferSize == 0) {
				node = node->next;
			}
		}

		return RegisterGlobalTrakerError::none;
	}

	Expect<ObserverPtr<GlobalTracker>, GetGlobalTrackerError> getGlobalTraker(const ConstAsciiStringView& name) noexcept {
		if (!hasExecutionSessions()) {
			return unexpected(GetGlobalTrackerError::noExecutionSession);
		}

		Expect<ObserverPtr<ExecutionSession>, NoExecutionSessionError> executionSessionExpect = getTopExecutionSession();
		if (!executionSessionExpect.hasValue()) {
			return unexpected(GetGlobalTrackerError::noExecutionSession);
		}

		auto nameAndGlobalTracker = executionSessionExpect.value()->globalTrackerMap.find(name);
		if (!nameAndGlobalTracker.hasValue()) {
			return unexpected(GetGlobalTrackerError::notFound);
		}
		GlobalTracker* globalTracker = nameAndGlobalTracker.value().valueAsPtr();
		return ObserverPtr<GlobalTracker>(globalTracker);
	}

	Bool isGlobalTrackerName(GlobalTracker* globalTraker, const ConstAsciiStringView& name) noexcept {
		if (globalTraker == nullptr) {
			return false;
		}
		return name == globalTraker->name;
	}

	// Allocator //
	struct AllocationInfo {
		void* ptr;
		Size size;

		template<typename Hasher>
			requires(IsHasherC<Hasher>)
		constexpr void hashAppend(Hasher& hasher) const noexcept {
			hasher.hashAppend(bitCast<Size>(ptr));
		}

		constexpr Bool operator==(const AllocationInfo rhs) const {
			const AllocationInfo& lhs = *this;
			return lhs.ptr == rhs.ptr;
		}
	};

	struct TrackedAllocator {
	public:
		using allocation_set = FlatHashSetAlloc<AllocationInfo, ExecutionSessionAlloc>;

	public:
		TrackedAllocatorId id;
		TrackedAllocatorDeallocateFunc deallocateFunc;
		OptionPtr<TopTrackedAllocator> top;
		ui64 numberOfTracks;
		ui64 numberOfUntracks;
		allocation_set allocationSet;
	};

	struct AllocationTrakerStorage {
	public:
		using allocator_map = PersistentHashMapAlloc<TrackedAllocatorId, TrackedAllocator, ExecutionSessionAlloc>;

	public:
		ui64 numberOfTracks;
		ui64 numberOfUntracks;
		allocator_map allocatorMap;
		AllocationTrakerStorage() : numberOfTracks(0)
			, numberOfUntracks(0), allocatorMap() {}
	};

	void destoryGlobalAllocationTraker(GlobalTracker& globalTracker) {
		OptionPtr<AllocationTrakerStorage> storageOption = globalTracker.getStoredAs<AllocationTrakerStorage>();
		if (storageOption.doesNotHaveValue()) {
			return;
		}
		AllocationTrakerStorage& allocationTrakerStorage = storageOption.value();

		DynArray<TrackedAllocator*, ExecutionSessionAlloc> trackedAllocators;
		trackedAllocators.reserve(allocationTrakerStorage.allocatorMap.size());

		for (auto [id, trackedAllocator] : allocationTrakerStorage.allocatorMap) {
			trackedAllocators.pushBack(&trackedAllocator);
		}
		sort(trackedAllocators.begin(), trackedAllocators.end()
			, [](TrackedAllocator* lhs, TrackedAllocator* rhs) -> Bool {
				return lhs->id < rhs->id;
			});

		for (TrackedAllocator* trackedAllocator : trackedAllocators) {
			auto foundAllocator = allocationTrakerStorage.allocatorMap.findIter(trackedAllocator->id);
			if (foundAllocator == allocationTrakerStorage.allocatorMap.end()) {
				continue;
			}

			if (trackedAllocator->deallocateFunc) {
				if (trackedAllocator->numberOfTracks != trackedAllocator->numberOfUntracks) {
					for (auto [ptr, size] : trackedAllocator->allocationSet) {
						trackedAllocator->deallocateFunc(ptr, size);
					}
				}
			}
		}
	}

	GlobalTracker createAllocationGlobalTraker() {
		return GlobalTracker(false,
			makeGlobalTrackerStorage<AllocationTrakerStorage>(),
			[](ObserverPtr<GlobalTracker>) -> GlobalTracker {
				return move(createAllocationGlobalTraker());
			},
			[](GlobalTracker& gt) -> void {
				destoryGlobalAllocationTraker(gt);
			},
			[](GlobalTracker& top) -> void {
				OptionPtr<AllocationTrakerStorage> storageOption = top.getStoredAs<AllocationTrakerStorage>();
				if (not storageOption.hasValue()) {
					return;
				}
				AllocationTrakerStorage& allocationTrakerStorage = storageOption.value();
				for (auto [id, trackedAllocator] : allocationTrakerStorage.allocatorMap) {
					if (trackedAllocator.top) {
						trackedAllocator.top.get()->setTrackedAllocator(&trackedAllocator);
					}
				}
			}
		);
	}

	Expect<ObserverPtr<GlobalTracker>, RegisterGlobalTrakerError> registerAllocationGlobalTraker(
		const ConstAsciiStringView& name, OptionPtr<TopGlobalTracker> top) noexcept {
		GlobalTracker gt = createAllocationGlobalTraker();
		gt.top = top;
		Expect<ObserverPtr<GlobalTracker>, RegisterGlobalTrakerError> registrationResult = registerGlobalTraker(name, move(gt));
		if (registrationResult.hasError()) {
			gt.destroyFunc(gt);
		}
		return registrationResult;
	}

	TrackAllocatorResult trackAllocator(ObserverPtr<GlobalTracker> allocationGlobalTraker,
		TrackedAllocatorDeallocateFunc deallocateFunc, OptionPtr<TopTrackedAllocator> topTrackedAllocator) noexcept {
		TrackAllocatorResult result{};

		if (allocationGlobalTraker == nullptr) {
			result.error = TrackAllocatorError::nullAllocationGlobalTracker;
			return result;
		}

		if (!hasExecutionSessions()) {
			result.error = TrackAllocatorError::noExecutionSession;
			return result;
		}

		OptionPtr<AllocationTrakerStorage> storageOption = allocationGlobalTraker->getStoredAs<AllocationTrakerStorage>();
		if (not storageOption.hasValue()) {
			result.error = TrackAllocatorError::wrongStorage;
			return result;
		}
		AllocationTrakerStorage& allocationTrakerStorage = storageOption.value();
		const TrackedAllocatorId id = allocationTrakerStorage.allocatorMap.size();

		TrackedAllocator trackedAllocator;
		trackedAllocator.numberOfTracks = 0;
		trackedAllocator.numberOfUntracks = 0;
		trackedAllocator.id = id;
		trackedAllocator.deallocateFunc = deallocateFunc;
		trackedAllocator.top = topTrackedAllocator;

		MapInsertResult insertResult = allocationTrakerStorage.allocatorMap.insert(id, move(trackedAllocator));
		result.trackedAllocator = ObserverPtr<TrackedAllocator>(insertResult.iter().keyValue().valueAsPtr());
		topTrackedAllocator.get()->setTrackedAllocator(result.trackedAllocator.get());
		return result;
	}

	UntrackAllocatorError untrackAllocator(ObserverPtr<GlobalTracker> allocationGlobalTraker,
		ObserverPtr<TrackedAllocator> trackedAllocator) noexcept {
		if (allocationGlobalTraker == nullptr) {
			return UntrackAllocatorError::nullAllocationGlobalTracker;
		}
		if (trackedAllocator == nullptr) {
			return UntrackAllocatorError::nullTrackedAllocator;
		}
		if (!hasExecutionSessions()) {
			return UntrackAllocatorError::noExecutionSession;
		}

		OptionPtr<AllocationTrakerStorage> storageOption = allocationGlobalTraker->getStoredAs<AllocationTrakerStorage>();
		if (not storageOption.hasValue()) {
			return UntrackAllocatorError::wrongStorage;
		}
		AllocationTrakerStorage& allocationTrakerStorage = storageOption.value();
		const TrackedAllocatorId id = trackedAllocator->id;

		auto foundAllocator = allocationTrakerStorage.allocatorMap.findIter(id);
		if (foundAllocator == allocationTrakerStorage.allocatorMap.end()) {
			return UntrackAllocatorError::allocaterNotFound;
		}

		if (trackedAllocator->deallocateFunc) {
			if (trackedAllocator->numberOfTracks != trackedAllocator->numberOfUntracks) {
				for (auto [ptr, size] : trackedAllocator->allocationSet) {
					trackedAllocator->deallocateFunc(ptr, size);
				}
			}
		}

		allocationTrakerStorage.allocatorMap.erase(foundAllocator);

		return UntrackAllocatorError::none;
	}

	TrackAllocationError trackAllocation(ObserverPtr<TrackedAllocator> trackedAllocator, void* ptr, const Size size) noexcept {
		if (trackedAllocator == nullptr) {
			return TrackAllocationError::nullTrackedAllocator;
		}

		SetInsertResult insertResult = trackedAllocator->allocationSet.insert(AllocationInfo{ ptr, size });
		if (insertResult.insertFailed()) {
			return TrackAllocationError::alreadyExist;
		}
		trackedAllocator->numberOfTracks++;

		return TrackAllocationError::none;
	}

	UntrackAllocationError untrackAllocation(ObserverPtr<TrackedAllocator> trackedAllocator, void* ptr, const natl::Size size) noexcept {
		if (trackedAllocator == nullptr) {
			return UntrackAllocationError::nullTrackedAllocator;
		}

		auto findAllocation = trackedAllocator->allocationSet.findIter(AllocationInfo{ ptr, 0 });
		if (findAllocation == trackedAllocator->allocationSet.end()) {
			return UntrackAllocationError::notFound;
		}
		trackedAllocator->allocationSet.erase(findAllocation);
		trackedAllocator->numberOfUntracks++;

		return UntrackAllocationError::none;
	}

	thread_local TopGlobalTracker allocationGlobalTrackerTop{};
	Bool isAllocationTrackingEnabled() noexcept {
		return allocationGlobalTrackerTop.getGlobalTracker() != nullptr;
	}
	Bool enableAllocationTracking() noexcept {
		if (isAllocationTrackingEnabled()) {
			return true;
		}
		Expect<ObserverPtr<GlobalTracker>, RegisterGlobalTrakerError> expectAllocationTracker
			= registerAllocationGlobalTraker("natl::AllocationTracker", &allocationGlobalTrackerTop);
		return expectAllocationTracker.hasValue();
	}
	OptionPtr<GlobalTracker> getAllocationGlobalTracker() noexcept {
		return allocationGlobalTrackerTop.getGlobalTracker();
	}
}
