#!/bin/bash
echo "🔧 Activating Emscripten..."
source ~/emsdk/emsdk_env.sh

echo "⚙️  Compiling test.cpp → WebAssembly..."
emcc test.cpp -o test.js \
  -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap"]' \
  -s NO_EXIT_RUNTIME=1 \
  -std=c++17

if [ $? -eq 0 ]; then
  echo "✅ Compiled successfully!"
  echo "▶️  Starting server at http://localhost:8080"
  python3 -m http.server 8080
else
  echo "❌ Compilation failed. Check errors above."
fi
