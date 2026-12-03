#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
// Treat filenames as UTF-8 on Windows. std::filesystem::path is converted to
// UTF-8 before being handed to stb, which then opens them with _wfopen.
#define STBI_WINDOWS_UTF8
#define STBIW_WINDOWS_UTF8
#include "stb_image.h"
#include "stb_image_write.h"
