#pragma once
#include <string>
#include <vector>

namespace deskmods {
struct Row {
    std::wstring name,status,button;
    bool enabled=false;
};
struct Panel {
    std::vector<Row> rows;
    bool open=false;
    int page=0;
    int toggle=-1,action=-1;
};
} // namespace deskmods
