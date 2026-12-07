# Distributed under the OSI-approved BSD 3-Clause License.  See accompanying
# file LICENSE.rst or https://cmake.org/licensing for details.

cmake_minimum_required(VERSION ${CMAKE_VERSION}) # this file comes with cmake

# If CMAKE_DISABLE_SOURCE_CHANGES is set to true and the source directory is an
# existing directory in our source tree, calling file(MAKE_DIRECTORY) on it
# would cause a fatal error, even though it would be a no-op.
if(NOT EXISTS "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-src")
  file(MAKE_DIRECTORY "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-src")
endif()
file(MAKE_DIRECTORY
  "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-build"
  "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-subbuild/lua54-populate-prefix"
  "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-subbuild/lua54-populate-prefix/tmp"
  "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-subbuild/lua54-populate-prefix/src/lua54-populate-stamp"
  "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-subbuild/lua54-populate-prefix/src"
  "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-subbuild/lua54-populate-prefix/src/lua54-populate-stamp"
)

set(configSubDirs Debug)
foreach(subDir IN LISTS configSubDirs)
    file(MAKE_DIRECTORY "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-subbuild/lua54-populate-prefix/src/lua54-populate-stamp/${subDir}")
endforeach()
if(cfgdir)
  file(MAKE_DIRECTORY "H:/AuroraVI-Cpp-v0.3.4-backbuffer-evidence-preview-source/AuroraVI-Foundation/build-independent/_deps/lua54-subbuild/lua54-populate-prefix/src/lua54-populate-stamp${cfgdir}") # cfgdir has leading slash
endif()
