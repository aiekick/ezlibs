cmake_minimum_required(VERSION 3.10)

set(PROJECT EzLibs_TestMesh)
enable_language(C CXX)
project(${PROJECT} CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_definitions(-DNOMINMAX)
endif()

file(GLOB_RECURSE PROJECT_TEST_SRC_RECURSE 
	${CMAKE_CURRENT_SOURCE_DIR}/*.cpp 
	${CMAKE_CURRENT_SOURCE_DIR}/*.h)
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} PREFIX Src FILES ${PROJECT_TEST_SRC_RECURSE})

file(GLOB SRC_RECURSE 
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezMesh/*.hpp
)
source_group(TREE ${EZ_LIBS_INCLUDE_DIR}/ezlibs PREFIX Lib FILES ${SRC_RECURSE})

add_executable(${PROJECT} 
	${SRC_RECURSE}
	${PROJECT_TEST_SRC_RECURSE}
)

set_target_properties(${PROJECT} PROPERTIES FOLDER tests/ezlibs)

target_include_directories(${PROJECT} PRIVATE 
	${CMAKE_CURRENT_SOURCE_DIR}
)

StageBuildInc()

##########################################################
##### TESTS ezMesh #######################################
##########################################################

AddTest("TestEzMeshNumbers_ReadWithADot")
AddTest("TestEzMeshNumbers_Refusals")

AddTest("TestEzMeshNormals_FlatTakesItsTriangle")
AddTest("TestEzMeshNormals_SmoothWeighsByArea")
AddTest("TestEzMeshNormals_AngleKeepsAnEdgeSharp")
AddTest("TestEzMeshNormals_WeldJoinsCloseVertices")
AddTest("TestEzMeshNormals_TurnedToTheGivenNormals")
AddTest("TestEzMeshNormals_NoAreaKeepsItsNormal")

AddTest("TestEzMeshObj_Triangle")
AddTest("TestEzMeshObj_PolygonIsAFan")
AddTest("TestEzMeshObj_GivenNormalsAndNegativeIndices")
AddTest("TestEzMeshObj_VertexColors")
AddTest("TestEzMeshObj_ReadPast")
AddTest("TestEzMeshObj_Errors")
AddTest("TestEzMeshObj_Files")

AddTest("TestEzMeshPly_Ascii")
AddTest("TestEzMeshPly_BinaryBothEndians")
AddTest("TestEzMeshPly_ReadPast")
AddTest("TestEzMeshPly_Errors")

AddTest("TestEzMeshGltf_Triangle")
AddTest("TestEzMeshGltf_IndexedNormalsColors")
AddTest("TestEzMeshGltf_NodeTransforms")
AddTest("TestEzMeshGltf_MirrorKeepsTheOutside")
AddTest("TestEzMeshGltf_StripAndFan")
AddTest("TestEzMeshGltf_MaterialColor")
AddTest("TestEzMeshGltf_FirstMeshOfTheScene")
AddTest("TestEzMeshGltf_Glb")
AddTest("TestEzMeshGltf_BufferBeside")
AddTest("TestEzMeshGltf_Errors")

AddTest("TestEzMeshObj_ModelKeepsItsObjects")
AddTest("TestEzMeshObj_ModelKeepsItsUvs")
AddTest("TestEzMeshPly_ModelKeepsItsVertices")
AddTest("TestEzMeshPly_ModelKeepsItsUvs")
AddTest("TestEzMeshGltf_ModelKeepsItsMeshesAndTheirPlaces")
AddTest("TestEzMeshGltf_ModelKeepsItsUvs")
