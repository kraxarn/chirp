include(FetchContent)

FetchContent_Declare(box3d
	GIT_REPOSITORY https://github.com/erincatto/box3d.git
	# Box3D is tagged, but still very experimental, so use latest commit for now
	GIT_TAG 804557eb957ae77454c33f09b34a23bd4ffb0708
	# C++ support is only required for samples
	PATCH_COMMAND git apply --reject "${CMAKE_CURRENT_SOURCE_DIR}/deps/patches/box3d-cxx.patch"
	UPDATE_DISCONNECTED ON
)

set(BOX3D_SANITIZE OFF)
set(BOX3D_COMPILE_WARNING_AS_ERROR OFF)
set(BOX3D_DOUBLE_PRECISION OFF)

if (ENABLE_SIMD)
	set(BOX3D_DISABLE_SIMD OFF)
else ()
	set(BOX3D_DISABLE_SIMD ON)
endif ()

message(STATUS "Downloading box3d")
FetchContent_MakeAvailable(box3d)
