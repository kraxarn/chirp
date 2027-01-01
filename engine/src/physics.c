#include "chirp/physics.h"
#include "chirp/logcategory.h"

#include "box3d/base.h"
#include "box3d/box3d.h"
#include "box3d/id.h"
#include "box3d/types.h"

#include <SDL3/SDL_assert.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_thread.h>

typedef struct
{
	b3TaskCallback *callback;
	void *context;
} task_info_t;

static void b3_log(const char *message)
{
	SDL_LogInfo(LOG_CATEGORY_PHYSICS, "%s", message);
}

static int b3_assert(const char *condition,
	const char *filename, const int line_number)
{
	SDL_AssertData assert_data = {
		.always_ignore = false,
		.trigger_count = 0,
		.condition = condition,
		.filename = filename,
		.linenum = line_number,
		.function = nullptr,
		.next = nullptr,
	};

	const SDL_AssertState sdl_assert_state = SDL_ReportAssertion(&assert_data,
		assert_data.function, assert_data.filename, assert_data.linenum);

	if (sdl_assert_state == SDL_ASSERTION_RETRY)
	{
		return 0;
	}

	if (sdl_assert_state == SDL_ASSERTION_BREAK)
	{
		SDL_AssertBreakpoint();
	}

	return 1;
}

static int task_fn(void *data)
{
	const task_info_t *info = data;
	info->callback(info->context);
	SDL_free(data);
	return 0;
}

static void *enqueue_task(b3TaskCallback *task, void *task_context,
	[[maybe_unused]] void *user_context, const b3TaskType task_type)
{
	// SDL uses a different signature than Box3D expects :/
	task_info_t *info = SDL_malloc(sizeof(task_info_t));
	info->callback = task;
	info->context = task_context;

	const char *task_name = b3GetTaskTypeName(task_type);
	SDL_Thread *thread = SDL_CreateThread(task_fn, task_name, info);
	if (thread == nullptr)
	{
		// TODO: Fatal error?
		SDL_LogError(LOG_CATEGORY_PHYSICS,
			"Failed to create thread: %s", SDL_GetError());
	}

	return thread;
}

static void finish_task(void *task, [[maybe_unused]] void *context)
{
	SDL_Thread *thread = task;

	int status = -1;
	SDL_WaitThread(thread, &status);
	if (status != 0)
	{
		// TODO: Fatal error?
		SDL_LogError(LOG_CATEGORY_PHYSICS,
			"Failed to wait for thread to finish: %d", status);
	}
}

bool physics_create(const Uint32 workers, b3WorldId *world)
{
	SDL_assert(b3GetWorldCount() == 0);

	b3SetLogFcn(b3_log);
	b3SetAssertFcn(b3_assert);

	b3WorldDef world_def = b3DefaultWorldDef();

	world_def.workerCount = workers;
	world_def.enqueueTask = enqueue_task;
	world_def.finishTask = finish_task;

	*world = b3CreateWorld(&world_def);
	if (world->index1 == 0)
	{
		return SDL_SetError("Failed to create world");
	}

	// Should be the same as world_def.workerCount
	SDL_LogInfo(LOG_CATEGORY_PHYSICS, "Using %d threads",
		b3World_GetWorkerCount(*world));

	return true;
}

void physics_destroy(const b3WorldId world)
{
	b3DestroyWorld(world);
}

int physics_sub_step_count(const Uint16 fps)
{
	// TODO: Do we want to use dt instead?
	// TODO: Test sub-step count with different frame-rates

	if (fps == 0)
	{
		return 1;
	}

	/*
	 * 30  FPS = 8 sub-steps
	 * 60  FPS = 4 sub-steps
	 * 120 FPS = 2 sub-steps
	 * 240 FPS = 1 sub-step
	 */

	constexpr float base_sub_step = 240.F;
	return (int) ((base_sub_step / (float) fps) + 1);
}
