#include "API.h"
#include <iostream>

int main() {
    Database db;
    if (!db.load()) {
        std::cout << "当前目录没有可读取的 bus.txt，未加载公交数据。\n";
        return 0;
    }

    std::cout << "站点数 " << db.stations.size()
              << "  线路数 " << db.lines.size()
              << "  运行记录数 " << db.records.size() << '\n';
    return 0;
}
