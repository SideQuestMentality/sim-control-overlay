# Copyright (C) 2026 SideQuestMentality
# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.20)
project(PackageDiscovery LANGUAGES CXX)
add_executable(discovery discovery.cpp)
target_compile_features(discovery PRIVATE cxx_std_17)
target_include_directories(discovery PRIVATE "${VerifiedBuild}/obs-studio-33.0.3/libobs" "${VerifiedBuild}")
target_link_libraries(discovery PRIVATE "${VerifiedBuild}/obs.lib")
