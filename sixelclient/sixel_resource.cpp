#include "sixel_resource.h"

#include <sixel.h>
#include <cstdio>
#include <vector>
#include <iostream>
#include <span>


int Write(char* data, int size, void* user) {
    std::string_view sv(data,size);
    std::cout << sv;
    std::cout.flush();
    //return std::fwrite(data, 1, size, stdout);
    return 0;
}







