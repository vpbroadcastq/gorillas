#include "sixel_resource.h"

#include <sixel.h>
#include <cstdio>
#include <vector>
#include <span>


int Write(char* data, int size, void* user) {
    return std::fwrite(data, 1, size, stdout);
    //return 0;
}







