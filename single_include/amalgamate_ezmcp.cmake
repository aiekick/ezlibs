# The amalgamation of ezMcp : one self-contained header, single_include/ezMcp.hpp,
# made from include/ezlibs/ezMcp/ezMcp.hpp, the platform
# defines of ezOS.hpp first.
#
#   cmake -DEZ_MCP_MODE=write -P single_include/amalgamate_ezmcp.cmake   writes it, the default
#   cmake -DEZ_MCP_MODE=check -P single_include/amalgamate_ezmcp.cmake   fails when it is stale

cmake_minimum_required(VERSION 3.10)

if(NOT DEFINED EZ_MCP_MODE)
    set(EZ_MCP_MODE "write")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/amalgamate.cmake")
ez_amalgamate(ezMcp ezMcp/ezMcp.hpp "ezOS.hpp" "${EZ_MCP_MODE}" amalgamate_ezmcp)
