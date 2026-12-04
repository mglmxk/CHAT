# CMake generated Testfile for 
# Source directory: /home/vboxuser/Desktop/CHAT
# Build directory: /home/vboxuser/Desktop/CHAT/build-tsan
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test([=[scenarios]=] "/home/vboxuser/Desktop/CHAT/build-tsan/chat_tests")
set_tests_properties([=[scenarios]=] PROPERTIES  _BACKTRACE_TRIPLES "/home/vboxuser/Desktop/CHAT/CMakeLists.txt;46;add_test;/home/vboxuser/Desktop/CHAT/CMakeLists.txt;0;")
add_test([=[deadlock]=] "/home/vboxuser/Desktop/CHAT/build-tsan/deadlock_test")
set_tests_properties([=[deadlock]=] PROPERTIES  _BACKTRACE_TRIPLES "/home/vboxuser/Desktop/CHAT/CMakeLists.txt;58;add_test;/home/vboxuser/Desktop/CHAT/CMakeLists.txt;0;")
add_test([=[thread_pool]=] "/home/vboxuser/Desktop/CHAT/build-tsan/thread_pool_test")
set_tests_properties([=[thread_pool]=] PROPERTIES  _BACKTRACE_TRIPLES "/home/vboxuser/Desktop/CHAT/CMakeLists.txt;62;add_test;/home/vboxuser/Desktop/CHAT/CMakeLists.txt;0;")
add_test([=[session_reaper]=] "/home/vboxuser/Desktop/CHAT/build-tsan/session_reaper_test")
set_tests_properties([=[session_reaper]=] PROPERTIES  _BACKTRACE_TRIPLES "/home/vboxuser/Desktop/CHAT/CMakeLists.txt;66;add_test;/home/vboxuser/Desktop/CHAT/CMakeLists.txt;0;")
add_test([=[archive]=] "/home/vboxuser/Desktop/CHAT/build-tsan/archive_test")
set_tests_properties([=[archive]=] PROPERTIES  _BACKTRACE_TRIPLES "/home/vboxuser/Desktop/CHAT/CMakeLists.txt;70;add_test;/home/vboxuser/Desktop/CHAT/CMakeLists.txt;0;")
