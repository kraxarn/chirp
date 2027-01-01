include(FetchContent)

FetchContent_Declare(flecs
	GIT_REPOSITORY https://github.com/SanderMertens/flecs.git
	GIT_TAG v4.2.0
	GIT_SHALLOW 1
	# Fix BSD support (and possibly others later)
	PATCH_COMMAND git apply --whitespace=fix --verbose "${CMAKE_CURRENT_SOURCE_DIR}/deps/patches/flecs-bsd.patch"
	UPDATE_DISCONNECTED ON
)

message(STATUS "Downloading flecs")

set(FLECS_STATIC ON)
set(FLECS_SHARED OFF)
set(FLECS_PIC OFF)
set(FLECS_TESTS OFF)

FetchContent_MakeAvailable(flecs)

target_compile_definitions(flecs_static PUBLIC
	FLECS_CUSTOM_BUILD
	FLECS_NO_OS_API_IMPL
	FLECS_MODULE
	FLECS_SYSTEM
	FLECS_PIPELINE
	FLECS_TIMER
	FLECS_QUERY_DSL
	FLECS_LOG
	FLECS_CACHED_QUERIES
	FLECS_CONSTRAINT_TRAITS
	FLECS_FRAME
	FLECS_PREFAB
)

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
	target_compile_definitions(flecs_static PUBLIC
		FLECS_REST
		FLECS_STATS
		FLECS_METRICS
		FLECS_META
		FLECS_SCRIPT_SHELL
	)
endif ()

# flecs doesn't natively support OpenBSD or NetBSD, but does support FreeBSD
if (BSD AND NOT CMAKE_SYSTEM_NAME STREQUAL "FreeBSD")
	target_compile_definitions(flecs_static PUBLIC
		ECS_TARGET_FREEBSD
		ECS_TARGET_POSIX
	)
endif ()
