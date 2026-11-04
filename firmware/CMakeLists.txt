# Projeto ESP-IDF do firmware da pulseira SoundWatch.
# Documentação oficial: ../docs/hardware/README.md
cmake_minimum_required(VERSION 3.16)

# Versão mostrada pelo comando "info" do console.
set(PROJECT_VER "0.1.0")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(soundwatch)
