#include "gpudriver.h"

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_stdinc.h>

#include <stddef.h>

const char *gpu_driver_names()
{
	// "vulkan, metal, direct3d12, webgpu"
	constexpr size_t gpu_drivers_len = 34;

	static char gpu_drivers[gpu_drivers_len];

	gpu_drivers[0] = '\0';

	for (auto i = 0; i < SDL_GetNumGPUDrivers(); i++)
	{
		SDL_strlcat(gpu_drivers, SDL_GetGPUDriver(i), gpu_drivers_len);
		if (i < SDL_GetNumGPUDrivers() - 1)
		{
			SDL_strlcat(gpu_drivers, ", ", gpu_drivers_len);
		}
	}

	gpu_drivers[SDL_strlen(gpu_drivers)] = '\0';
	return gpu_drivers;
}
