add_subdirectory(ecs)
add_subdirectory(game)

target_sources(${EXEC_NAME} PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/args.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/assethelper.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/camera.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/ecs.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/engineconfig.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/game.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/gameloader.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/gpudevicedriver.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/gpudriver.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/gpushaderformat.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/main.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/model.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/nkui.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/physicsconfig.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/resources.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/shader.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/systeminfo.c"
)
