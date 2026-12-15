cmake_minimum_required(VERSION 3.30)
project(LangulusAnnies
   VERSION         1.0.0
   DESCRIPTION     "Langulus container library - compose your own containers"
   HOMEPAGE_URL    https://langulus.com
)

# Check if this project is built as standalone, or a part of something else		
if (PROJECT_IS_TOP_LEVEL OR NOT LANGULUS)
   set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
   set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin)
   set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/lib)
   include(LangulusUtilities.cmake)
   fetch_langulus_module(Fractalloc GIT_TAG wip)
   fetch_langulus_module(Percist GIT_TAG wip)
endif()

# Build and install Annies library												
add_langulus_component(LangulusAnnies
   SOURCES  source/Many.cpp
            source/Tag.cpp
            source/Recipe.cpp
            source/Neat.cpp
   INCLUDE_DIRECTORIES include
   COMPONENTS LangulusFractalloc LangulusPercist
)

if(LANGULUS_OPTION_TESTING)
   enable_testing()
   add_subdirectory(test)
endif()