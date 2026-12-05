# Audited source archive pins for the optional Windows x64 dependency set.
# Archive hashes are over the exact GitHub codeload tarballs recorded below.
set(GD101_GLEW_VERSION "2.3.1")
set(GD101_GLEW_SOURCE "https://github.com/nigels-com/glew/tree/glew-2.3.1")
set(GD101_GLEW_ARCHIVE "https://codeload.github.com/nigels-com/glew/tar.gz/refs/tags/glew-2.3.1")
set(GD101_GLEW_COMMIT "285c35d395979771f9409710b2d401db8026e15a")
set(GD101_GLEW_SHA256 "17eb971669e6a6e6192ac1a3a71e12825dd4c87b358c28c2936d1380d72f4fe2")
set(GD101_GLEW_LICENSE "LICENSE.txt")
# GLEW's codeload archive omits generated headers/sources. These are the pinned
# inputs consumed by its auto/Makefile code generation before CMake can build.
set(GD101_GLEW_OPENGL_REGISTRY_COMMIT "6af574a14089ccfee87efe230ebcdd8742859813")
set(GD101_GLEW_OPENGL_REGISTRY_ARCHIVE "https://codeload.github.com/KhronosGroup/OpenGL-Registry/tar.gz/6af574a14089ccfee87efe230ebcdd8742859813")
set(GD101_GLEW_OPENGL_REGISTRY_SHA256 "fa80b86e5c2d91c3088b67a128d4070f2520dac6bb823f0538f4870ec9e50942")
set(GD101_GLEW_EGL_REGISTRY_COMMIT "aa39a34729e6d20b0b982e279c351976a5c91075")
set(GD101_GLEW_EGL_REGISTRY_ARCHIVE "https://codeload.github.com/KhronosGroup/EGL-Registry/tar.gz/aa39a34729e6d20b0b982e279c351976a5c91075")
set(GD101_GLEW_EGL_REGISTRY_SHA256 "30de85cedb5be74632ac283c9a645705016e2779845fc4e15d8bea0dd0ad44c4")
set(GD101_GLEW_FIXES_COMMIT "b63c8d3e676097d610efda64870cbe6f10543bd3")
set(GD101_GLEW_FIXES_ARCHIVE "https://codeload.github.com/nigels-com/glfixes/tar.gz/b63c8d3e676097d610efda64870cbe6f10543bd3")
set(GD101_GLEW_FIXES_SHA256 "b51c591faa862b5678dfb27aee3aeb58042fd5cdf6b1e09c926622ce3690eaab")

set(GD101_ZLIB_VERSION "1.4")
set(GD101_ZLIB_SOURCE "https://github.com/madler/zlib/tree/v1.4")
set(GD101_ZLIB_ARCHIVE "https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.4")
set(GD101_ZLIB_COMMIT "99623ef7097352da7993ba614161fd6a311e046e")
set(GD101_ZLIB_SHA256 "4331355048e286908260fdbeaa0b8cf75ceaf2907c75855a093a6487c7032aaa")
set(GD101_ZLIB_LICENSE "LICENSE")

set(GD101_PNG_VERSION "1.6.59")
set(GD101_PNG_SOURCE "https://github.com/glennrp/libpng/tree/v1.6.59")
set(GD101_PNG_ARCHIVE "https://codeload.github.com/glennrp/libpng/tar.gz/refs/tags/v1.6.59")
set(GD101_PNG_COMMIT "cd952f49f95bb27154ae77dbb103032d95f6e580")
set(GD101_PNG_SHA256 "2540302a1844ad2b2b501977abecfa850f265f97b78f065a712ab4074a89f5b5")
set(GD101_PNG_LICENSE "LICENSE")

set(GD101_JPEG_VERSION "3.2.1")
set(GD101_JPEG_SOURCE "https://github.com/libjpeg-turbo/libjpeg-turbo/tree/3.2.1")
set(GD101_JPEG_ARCHIVE "https://codeload.github.com/libjpeg-turbo/libjpeg-turbo/tar.gz/refs/tags/3.2.1")
set(GD101_JPEG_COMMIT "7b4993786d856cbccabfc0ed2f923ba000e326cc")
set(GD101_JPEG_SHA256 "6f5819c51649bce2571a23b1b0cd41eae2f57fc3f8908c7ec9e7047efb65ca13")
set(GD101_JPEG_LICENSE "LICENSE.md")

# libsdl-org's GitHub repository mirrors libtiff release sources.
set(GD101_TIFF_VERSION "4.7.2")
set(GD101_TIFF_SOURCE "https://github.com/libsdl-org/libtiff/tree/v4.7.2")
set(GD101_TIFF_ARCHIVE "https://codeload.github.com/libsdl-org/libtiff/tar.gz/refs/tags/v4.7.2")
set(GD101_TIFF_COMMIT "d01a94be176f5f6a87f7ee1c0b32e65416aa2b4d")
set(GD101_TIFF_SHA256 "dd030ae5d6483033bd88d840fc97e36adc3022b844d9d896a3b5a50f2d660d6f")
set(GD101_TIFF_LICENSE "LICENSE.md")
