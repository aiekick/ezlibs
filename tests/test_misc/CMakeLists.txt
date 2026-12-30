cmake_minimum_required(VERSION 3.10)

set(PROJECT EzLibs_TestMisc)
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

file(GLOB EZ_LIBS_SOURCE
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezCmdProcessor.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezClass.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezGraph.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezFdGraph.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezStr.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezVariant.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezEmbed.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezSqlite.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezStackString.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezCnt.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezXml.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezLog.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezSha.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezSingleton.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezTemplater.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezFigFont.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezHwm.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezExpected.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezPlugin.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/ezProcess.hpp
	${EZ_LIBS_INCLUDE_DIR}/ezlibs/wip/derived/ezQrCode.hpp)
source_group(TREE ${EZ_LIBS_INCLUDE_DIR}/ezlibs PREFIX Libs FILES ${EZ_LIBS_SOURCE})

file(GLOB_RECURSE PROJECT_TEST_RES_RECURSE 
	${CMAKE_CURRENT_SOURCE_DIR}/res/*.*)
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/res PREFIX Res FILES ${PROJECT_TEST_RES_RECURSE})

add_executable(${PROJECT} 
	${EZ_LIBS_SOURCE}
	${PROJECT_TEST_RES_RECURSE}
	${PROJECT_TEST_SRC_RECURSE}
)

set_target_properties(${PROJECT} PROPERTIES FOLDER tests/ezlibs)

target_include_directories(${PROJECT} PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
)

# the plugin the tests of ezPlugin load : its interface, and where it was built
add_dependencies(${PROJECT} EzLibs_TestPluginFixture)
target_include_directories(${PROJECT} PRIVATE $<TARGET_PROPERTY:EzLibs_TestPluginFixture,INTERFACE_INCLUDE_DIRECTORIES>)
target_compile_definitions(${PROJECT} PRIVATE EZ_TEST_PLUGIN_PATH="$<TARGET_FILE:EzLibs_TestPluginFixture>")

if(WIN32) # ezHwm reads the gpu load through the pdh counters
	target_link_libraries(${PROJECT} PRIVATE pdh)
else() # ezPlugin opens the shared libraries through dl
	target_link_libraries(${PROJECT} PRIVATE ${CMAKE_DL_LIBS})
endif()

StageBuildInc()

# the resources the tests of ezEmbed read back, embedded as an app embeds its own
include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/ezEmbed.cmake)
ezEmbedResources(${PROJECT} TEST_TEXT TXT ${CMAKE_CURRENT_SOURCE_DIR}/../res/ezEmbed.txt)

##########################################################
##### TESTS EzCmdProcessor ###############################
##########################################################

AddTest("TestEzCmdProcessor_Basis")

##########################################################
##### TESTS EzClass ######################################
##########################################################

AddTest("TestEzClass_DisableCopyAndMoveKeepsTheOwnConstructor")
AddTest("TestEzClass_DisableConstructorsKeepsOnlyTheDefaultOne")
AddTest("TestEzClass_DisableDestructorsGivesAVirtualDestructor")

##########################################################
##### TESTS EzGraph ######################################
##########################################################

AddTest("TestEzGraph_Building")
AddTest("TestEzGraph_Evaluation")

##########################################################
##### TESTS EzFdGraph ####################################
##########################################################

AddTest("TestEzFdGraph_AddNodesAndLinks")
AddTest("TestEzFdGraph_InitScatter")
AddTest("TestEzFdGraph_EnergyDecreases")
AddTest("TestEzFdGraph_LinkAttractionPullsTogether")
AddTest("TestEzFdGraph_AlignLinksLevelsTheRow")
AddTest("TestEzFdGraph_SeparateOverlapsEnforcesMinGap")
AddTest("TestEzFdGraph_LockedNodeStaysPut")
AddTest("TestEzFdGraph_DisabledForcesNoMotion")
AddTest("TestEzFdGraph_ClampForces")
AddTest("TestEzFdGraph_DerivedDatasAndOverride")
AddTest("TestEzFdGraph_DisabledNodeIsInert")
AddTest("TestEzFdGraph_CustomFunctorRegisterAndTune")

##########################################################
##### TESTS EzEmbed ######################################
##########################################################

if(NOT WIN32)
	AddTest("TestEzEmbed_AnEmbeddedResourceGivesItsBytes")
	AddTest("TestEzEmbed_AnUnknownResourceGivesNothing")
endif()

##########################################################
##### TESTS EzVariant ####################################
##########################################################

AddTest("TestEzVariant_GetFReadsADotUnderACommaLocale")
AddTest("TestEzVariant_GettersLeaveTheLocaleOfTheApp")
AddTest("TestEzVariant_IntegersReadTheLeadingNumber")
AddTest("TestEzVariant_StringToNumberReadsADotUnderACommaGlobalLocale")

##########################################################
##### TESTS EzStr ########################################
##########################################################

AddTest("TestEzStr_SplitStringToList")
AddTest("TestEzStr_SplitStringToVector")
AddTest("TestEzStr_SplitStringToSet")
AddTest("TestEzStr_StringToNumber")
AddTest("TestEzStr_StringToNumberVector")
AddTest("TestEzStr_ToUpper")
AddTest("TestEzStr_ToLower")
AddTest("TestEzStr_ToHex")
AddTest("TestEzStr_ToHexStr")
AddTest("TestEzStr_ToDecStr")
AddTest("TestEzStr_StrContains")
AddTest("TestEzStr_ReplaceString")
AddTest("TestEzStr_GetCountOccurence")
AddTest("TestEzStr_GetCountOccurenceInSection")
AddTest("TestEzStr_GetDigitsCountOfAIntegralNumber")
AddTest("TestEzStr_SearchForPatternWithWildcards")
AddTest("TestEzStr_ExtractWildcardsFromPattern")
AddTest("TestEzStr_ToStr")
AddTest("TestEzStr_ToStrFromArray")
AddTest("TestEzStr_ToStrTemplate")
AddTest("TestEzStr_SplitStringToListInversion")
AddTest("TestEzStr_SplitStringToListEmpty")
AddTest("TestEzStr_SplitStringToVectorEmpty")
AddTest("TestEzStr_SplitStringToSetEmpty")
AddTest("TestEzStr_StringToNumberEdgeCases")
AddTest("TestEzStr_StringToNumberVectorEmpty")
AddTest("TestEzStr_ToHexEdgeCases")
AddTest("TestEzStr_ToHexStrEdgeCases")
AddTest("TestEzStr_ToDecStrEdgeCases")
AddTest("TestEzStr_StrContainsEdgeCases")
AddTest("TestEzStr_ReplaceStringEdgeCases")
AddTest("TestEzStr_GetCountOccurenceEdgeCases")
AddTest("TestEzStr_GetCountOccurenceInSectionEdgeCases")
AddTest("TestEzStr_GetDigitsCountOfAIntegralNumberEdgeCases")
AddTest("TestEzStr_SearchForPatternWithWildcardsEdgeCases")
AddTest("TestEzStr_ExtractWildcardsFromPatternEdgeCases")

##########################################################
##### TESTS EzStackString ################################
##########################################################

AddTest("TestEzStackString_Constructor_CopyMove")
AddTest("TestEzStackString_Append_CStr")
AddTest("TestEzStackString_Append_Char")
AddTest("TestEzStackString_OperatorPlusEqual")
AddTest("TestEzStackString_HeapSwitch")
AddTest("TestEzStackString_Clear")
AddTest("TestEzStackString_Find")
AddTest("TestEzStackString_Substr")
AddTest("TestEzStackString_OperatorAt")
AddTest("TestEzStackString_HeapDisabled")

##########################################################
##### TESTS EzCnt ########################################
##########################################################

AddTest("TestEzCnt_Generic")
AddTest("TestEzCnt_OneTypename")
AddTest("TestEzCnt_TwoTypename")
AddTest("TestEzCnt_OrderableDico_IteratesByAscendingOrder")
AddTest("TestEzCnt_OrderableDico_SameOrderKeepsInsertion")
AddTest("TestEzCnt_OrderableDico_RefusesAKeyAlreadyThere")
AddTest("TestEzCnt_OrderableDico_FindsByKey")
AddTest("TestEzCnt_OrderableDico_ClearEmptiesIt")

##########################################################
##### TESTS EzXml ########################################
##########################################################

AddTest("TestEzXml_ParsingOK")
AddTest("TestEzXml_ParsingNOK_0")
AddTest("TestEzXml_ParsingNOK_1")
AddTest("TestEzXml_Writing_1")
AddTest("TestEzXml_EscapeUnescapeXml")
AddTest("TestEzXml_EscapeSequenceIsNotDecoded")
AddTest("TestEzXml_RoundTripSpecialChars")
AddTest("TestEzXml_GetAttributes")
AddTest("TestEzXml_NodeOperations")
AddTest("TestEzXml_GetOrAddChild")
AddTest("TestEzXml_GetChildNull")
AddTest("TestEzXml_AddChilds")
AddTest("TestEzXml_AttributeWithTemplateTypes")
AddTest("TestEzXml_ReplaceAll")
AddTest("TestEzXml_ParsesAPrologueAndADoctype")
AddTest("TestEzXml_ParsesAttributesSpreadOverLines")
AddTest("TestEzXml_ContentOpeningWithANewLineIsKept")

##########################################################
##### TESTS EzFigFont ####################################
##########################################################

AddTest("TestEzFigFont_LoadAndPrint")

##########################################################
##### TESTS EzSha ########################################
##########################################################

AddTest("TestEzSha_0")

##########################################################
##### TESTS EzLog #########################################
##########################################################

AddTest("TestEzLog_LogSimpleString")
AddTest("TestEzLog_LogSimpleStringByType")
AddTest("TestEzLog_LogStringWithFunction")
AddTest("TestEzLog_LogStringByTypeWithFunction")
AddTest("TestEzLog_VerboseMode")
AddTest("TestEzLog_LogMacros")
AddTest("TestEzLog_LogLightMacros")
AddTest("TestEzLog_LogDebugMacros")
AddTest("TestEzLog_CustomLogFunctor")
AddTest("TestEzLog_LongMessage")
AddTest("TestEzLog_CloseAndReopen")

##########################################################
##### TESTS EzSingleton ##################################
##########################################################

AddTest("TestEzSingleton_InitDefault")
AddTest("TestEzSingleton_InitWithArg")
AddTest("TestEzSingleton_NoDefaultCtorRequired")
AddTest("TestEzSingleton_SecondInitRebuildsInstance")
AddTest("TestEzSingleton_UnitThenReInit")
AddTest("TestEzSingleton_RefIsSameInstanceAsInit")
AddTest("TestEzSingleton_SharedInitAndRef")
AddTest("TestEzSingleton_SharedRefSurvivesUnit")

##########################################################
##### TESTS EzSqlite #####################################
##########################################################

AddTest("TestEzSqlite_EmptySQL")
AddTest("TestEzSqlite_SimpleSelect")
AddTest("TestEzSqlite_SyntaxError_SelectFrom")
AddTest("TestEzSqlite_SyntaxError_CreateTableMissingParenOrAs")
AddTest("TestEzSqlite_SyntaxError_InsertMissingInto")
AddTest("TestEzSqlite_SyntaxError_InsertValuesNoParens")
AddTest("TestEzSqlite_SyntaxError_UpdateNoSet")
AddTest("TestEzSqlite_SyntaxError_DeleteNoFrom")
AddTest("TestEzSqlite_SyntaxError_OrderWithoutBy")
AddTest("TestEzSqlite_SyntaxError_LimitNoValue")
AddTest("TestEzSqlite_SyntaxError_ParensUnbalancedOpen")
AddTest("TestEzSqlite_SyntaxError_ParensUnbalancedClose")
AddTest("TestEzSqlite_SyntaxError_SelectTrailingCommaBeforeFrom")
AddTest("TestEzSqlite_SyntaxError_MultiLine_ShowLocation")
AddTest("TestEzSqlite_QueryBuilder_InsertQuery")
AddTest("TestEzSqlite_QueryBuilder_UpdateQuery")
AddTest("TestEzSqlite_QueryBuilder_InsertIfNotExist")
AddTest("TestEzSqlite_QueryBuilder_WithSubQuery")
AddTest("TestEzSqlite_QueryBuilder_MultipleWhereConditions")

##########################################################
##### TESTS EzScreen #####################################
##########################################################

AddTest("TestEzScreen_FloorNb_Scalar_Float")
AddTest("TestEzScreen_FloorNb_Scalar_Double")
AddTest("TestEzScreen_FloorNb_Scalar_Int_NoOp")
AddTest("TestEzScreen_FloorNb_Vec4_Float")
AddTest("TestEzScreen_FloorNb_Vec4_Int_NoOp")
AddTest("TestEzScreen_GetScreenRectWithSize_Pillarbox")
AddTest("TestEzScreen_GetScreenRectWithSize_Letterbox")
AddTest("TestEzScreen_GetScreenRectWithRatio_2dot0_Letterbox")
AddTest("TestEzScreen_GetScreenRectWithRatio_0dot5_Pillarbox")
AddTest("TestEzScreen_ScreenToWorld_Centered_YDown_And_YUp")
AddTest("TestEzScreen_CenteredZoom_KeepPointUnderMouse")
AddTest("TestEzScreen_ZoomedTranslation_YDown")
AddTest("TestEzScreen_ComputeFitScalePx")
AddTest("TestEzScreen_ComputeFitToContent")

##########################################################
##### TESTS EzQrCode #####################################
##########################################################

if (TESTING_WIP)
	AddTest("TestEzQrCodeBase")
endif()

##########################################################
##### TESTS EzTemplater ##################################
##########################################################

AddTest("TestEzTemplater_SimpleTag")
AddTest("TestEzTemplater_MissingTagIsIgnored")
AddTest("TestEzTemplater_DisabledTag")
AddTest("TestEzTemplater_MultiLineBlockEnabled")
AddTest("TestEzTemplater_MultiLineBlockDisabled")
AddTest("TestEzTemplater_NestedBlocks")
AddTest("TestEzTemplater_IndentPreservedForMultilineValue")
AddTest("TestEzTemplater_SyntaxError_UnmatchedClose")
AddTest("TestEzTemplater_SyntaxError_UnclosedBlock")
AddTest("TestEzTemplater_GetUsedTagInfos_Basic")
AddTest("TestEzTemplater_GetUsedTagInfos_MultilineValue")
AddTest("TestEzTemplater_SaveToFile")
AddTest("TestEzTemplater_LoadFromFile")
AddTest("TestEzTemplater_Exception_CloseBeforeOpen")
AddTest("TestEzTemplater_Exception_MissingCloseSimpleTag")
AddTest("TestEzTemplater_Exception_UnclosedMultilineBlock")
AddTest("TestEzTemplater_Exception_UnclosedNestedBlock")
AddTest("TestEzTemplater_Exception_StrayClosingTag")

##########################################################
##### TESTS EzHwm ########################################
##########################################################

AddTest("TestEzHwm_CreateReturnsInitializedSampler")
AddTest("TestEzHwm_PercentsStayInRange")
AddTest("TestEzHwm_SampleAfterUnitIsSafe")
AddTest("TestEzHwm_NvmlTakesTheBusiestSampleOfTheProcess")
AddTest("TestEzHwm_NvmlFromAMissingLibraryIsNotLoaded")
AddTest("TestEzHwm_TheGpuMeasureStandsThroughNvml")
AddTest("TestEzHwm_ADrmEngineLineGivesItsBusyTime")
AddTest("TestEzHwm_AGpuOpenedAfterTheStartIsMeasured")

##########################################################
##### TESTS EzExpected ###################################
##########################################################

AddTest("TestEzExpected_HoldsValue")
AddTest("TestEzExpected_HoldsError")
AddTest("TestEzExpected_ReturnedFromFunction")
AddTest("TestEzExpected_ValueOr")
AddTest("TestEzExpected_ArrowReachesValue")
AddTest("TestEzExpected_ValueIsMutable")
AddTest("TestEzExpected_CopyIsIndependent")
AddTest("TestEzExpected_MoveCarriesValue")
AddTest("TestEzExpected_AssignSwitchesState")
AddTest("TestEzExpected_NoDefaultCtorRequired")
AddTest("TestEzExpected_DestroysWhatItHolds")

##########################################################
##### TESTS EzWindowsMacros ##############################
##########################################################

AddTest("TestEzWindowsMacros_ArgsAndSdfSurviveTheMacros")

##########################################################
##### TESTS EzPlugin #####################################
##########################################################

AddTest("TestEzPlugin_DllExtensionIsKnown")
AddTest("TestEzPlugin_NeverLoadedInstanceIsDestroyable")
AddTest("TestEzPlugin_MissingFileFails")
AddTest("TestEzPlugin_LibraryWithoutSymbolsIsNotAPlugin")
AddTest("TestEzPlugin_UnitTwiceIsSafe")
AddTest("TestEzPlugin_LoadsAPlugin")
AddTest("TestEzPlugin_SecondInitUnitsTheFirst")
AddTest("TestEzPlugin_RelativePathLoads")

##########################################################
##### TESTS EzProcess ####################################
##########################################################

if(UNIX)
	AddTest("TestEzProcess_ItAnswersEachLine")
	AddTest("TestEzProcess_ALineComesWhole")
	AddTest("TestEzProcess_NothingIsInterpreted")
	AddTest("TestEzProcess_ItsEndIsKnown")
	AddTest("TestEzProcess_TheProgramGetsSigpipeBack")
	AddTest("TestEzProcess_AnEndlessLineIsItsEnd")
	AddTest("TestEzProcess_AProgramThatIsNotThere")
	AddTest("TestEzProcess_OneStartedAloneGoesOnWithoutUs")
	AddTest("TestEzProcess_OneThatCanNotStartAlone")
else()
	AddTest("TestEzProcess_ElsewhereItIsSaid")
endif()
