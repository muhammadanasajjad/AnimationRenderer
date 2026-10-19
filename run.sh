cmake -S . -B build -G Ninja
cmake --build build
QT_QPA_PLATFORM=xcb QT_OPENGL=desktop ./build/AnimationRasteriser
