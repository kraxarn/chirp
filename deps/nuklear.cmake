include(FetchContent)

FetchContent_Declare(nuklear
	GIT_REPOSITORY https://github.com/Immediate-Mode-UI/Nuklear.git
	GIT_TAG v4.13.4
	GIT_SHALLOW 1
)

message(STATUS "Downloading nuklear")
FetchContent_MakeAvailable(nuklear)
