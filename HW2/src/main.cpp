#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <cmath>
#include <vector>
#include <algorithm>
#include <climits>
#include <map> 

using namespace std;

// Tech 結構
struct Tech {
    string name;
    int numLibCells;
    Tech(string n = "", int num = 0) : name(n), numLibCells(num) {}
};

// LibCell 結構
struct LibCell {
    string name;
    unordered_map<string, pair<int, int>> techSize;

    void addTechSize(const string& tech, int w, int h) {
        techSize[tech] = make_pair(w, h);
    }

    int getArea(const string& tech) const {
        auto it = techSize.find(tech);
        if (it != techSize.end()) {
            return it->second.first * it->second.second;
        }
        return 0;
    }
};

// 前置宣告
struct Net;
struct Die;  
struct Cell; 
struct DLLNode;

// Die 結構
struct Die {
    string name;
    string tech;
    long long totalArea;
    long long usableArea;
    long long usedArea;
    unordered_set<Cell*> placedCells;

    Die(string n, string t, int width, int height, int utilization)
        : name(n), tech(t), totalArea((long long)width * height), usedArea(0) {
        usableArea = totalArea * utilization / 100;
    }

    bool addCell(Cell* cell);
    bool removeCell(Cell* cell);
    void initCellGain(Cell* cell);
};

// Net 結構
struct Net {
    string name;
    unordered_set<Cell*> connectedCells;
    int netWeight;
    int numCell;
    int numCellsInDieA;
    int numCellsInDieB;
    Net(string n, int weight) : name(n), netWeight(weight), numCell(0) {}

    void addConnectedCell(Cell* cell);
};

// Cell 結構
struct Cell {
    string name;
    LibCell* libCell;
    unordered_set<Net*> connectedNets;
    Die* currentDie;
    long long gain=0;
    bool locked = false;
    DLLNode* bucketNode = nullptr;  // 指向 bucket 中的節點
    int areaA=0;
    int areaB=0;
    int diff=0;

    Cell(string n, LibCell* lib, Die* dieA, Die* dieB) : name(n), libCell(lib), currentDie(NULL), gain(0) {
        areaA = getAreaOnTech(dieA->tech);
        areaB = getAreaOnTech(dieB->tech);
        diff = areaA - areaB; // 計算 area 差值
    }

    void addConnectedNet(Net* net);
    int getAreaOnTech(const string& tech) const;
    void setCurrentDie(Die* die);
    void calculateGain();
};

// 下面是方法的具體實現：

// Die 結構的方法
bool Die::addCell(Cell* cell) {
    long long area = (long long)cell->getAreaOnTech(tech);
    if (usedArea + area <= usableArea) {
        placedCells.insert(cell);
        usedArea += area;
        cell->setCurrentDie(this);
        for (Net* net : cell->connectedNets) {
            if (this->name == "DieA") {
                net->numCellsInDieA++;
            } else if (this->name == "DieB") {
                net->numCellsInDieB++;
            }
        }
        return true;
    }
    return false;
}

bool Die::removeCell(Cell* cell) {
    if (placedCells.count(cell)) {
        usedArea -= (long long)cell->getAreaOnTech(tech);
        placedCells.erase(cell);
        cell->setCurrentDie(NULL);
        for (Net* net : cell->connectedNets) {
            if (this->name == "DieA") {
                net->numCellsInDieA--;
            } else if (this->name == "DieB") {
                net->numCellsInDieB--;
            }
        }
        return true;
    }
    return false;
}

void Die::initCellGain(Cell* cell) {
    long long gain = 0;
    for (Net* net : cell->connectedNets) {
        if (this->name == "DieA") {
            if (net->numCellsInDieA == 1) {
                gain += net->netWeight;
            } else if (net->numCellsInDieB == 0) {
                gain -= net->netWeight;
            }
        } else {
            if (net->numCellsInDieB == 1) {
                gain += net->netWeight;
            } else if (net->numCellsInDieA == 0) {
                gain -= net->netWeight;
            }
        }
    }
    cell->gain = gain;
}

// Net 結構的方法
void Net::addConnectedCell(Cell* cell) {
    connectedCells.insert(cell);
    numCell = connectedCells.size();
}

// Cell 結構的方法
void Cell::addConnectedNet(Net* net) {
    connectedNets.insert(net);
}

int Cell::getAreaOnTech(const string& tech) const {
    return libCell->getArea(tech);
}

void Cell::setCurrentDie(Die* die) {
    currentDie = die;
}

void Cell::calculateGain() {
    if (currentDie) {
        currentDie->initCellGain(this);
    }
}

// Doubly Linked List Node
struct DLLNode {
    Cell* cell;
    DLLNode* prev;
    DLLNode* next;
    DLLNode(Cell* c) : cell(c), prev(nullptr), next(nullptr) {}
};

// Double Linked List
struct DoublyLinkedList {
    DLLNode* head;
    DLLNode* tail;

    DoublyLinkedList() : head(nullptr), tail(nullptr) {}

    void addCell(Cell* cell) {
        if (cell->locked || cell->bucketNode) return;

        DLLNode* newNode = new DLLNode(cell);
        cell->bucketNode = newNode;

        if (!head) {
            head = tail = newNode;
        } else {
            tail->next = newNode;
            newNode->prev = tail;
            tail = newNode;
        }
    }

    void removeCell(Cell* cell) {
        DLLNode* node = cell->bucketNode;
        if (!node) return;

        if (node->prev) node->prev->next = node->next;
        if (node->next) node->next->prev = node->prev;
        if (node == head) head = node->next;
        if (node == tail) tail = node->prev;

        delete node;
        cell->bucketNode = nullptr;
    }

    Cell* popFront() {
        if (!head) return nullptr;

        DLLNode* toRemove = head;
        Cell* cell = toRemove->cell;

        head = toRemove->next;
        if (head) head->prev = nullptr;
        else tail = nullptr;  

        delete toRemove;
        cell->bucketNode = nullptr;
        return cell;
    }

    bool isEmpty() const {
        return head == nullptr;
    }
};

// Parser
void parseInput(const string& filename,
                unordered_map<string, Tech>& techMap,
                unordered_map<string, LibCell*>& libCellMap,
                unordered_map<string, Cell*>& cellMap,
                unordered_map<string, Net*>& netMap,
                Die*& dieA,
                Die*& dieB,
                int& dieWidth, int& dieHeight) {
    ifstream fin(filename.c_str());
    string line;
    string currentTech;

    while (getline(fin, line)) {
        if (line.empty() || line[0] == '/') continue;
        istringstream iss(line);
        string keyword;
        iss >> keyword;

        if (keyword == "NumTechs") {
            continue;
        } else if (keyword == "Tech") {
            int numLibs;
            iss >> currentTech >> numLibs;
            techMap[currentTech] = Tech(currentTech, numLibs);
        } else if (keyword == "LibCell") {
            string libName;
            int w, h;
            iss >> libName >> w >> h;
            if (!libCellMap.count(libName)) {
                libCellMap[libName] = new LibCell();
                libCellMap[libName]->name = libName;
            }
            libCellMap[libName]->addTechSize(currentTech, w, h);
        } else if (keyword == "DieSize") {
            iss >> dieWidth >> dieHeight;
        } else if (keyword == "DieA") {
            string tech;
            int util;
            iss >> tech >> util;
            dieA = new Die("DieA", tech, dieWidth, dieHeight, util);
        } else if (keyword == "DieB") {
            string tech;
            int util;
            iss >> tech >> util;
            dieB = new Die("DieB", tech, dieWidth, dieHeight, util);
        } else if (keyword == "NumCells" || keyword == "NumNets") {
            continue;
        } else if (keyword == "Cell") {
            string cellName, libName;
            iss >> cellName >> libName;
            cellMap[cellName] = new Cell(cellName, libCellMap[libName], dieA, dieB);
        } else if (keyword == "Net") {
            string netName;
            int numCells, weight;
            iss >> netName >> numCells >> weight;
            Net* net = new Net(netName, weight);
            netMap[netName] = net;

            for (int i = 0; i < numCells; ++i) {
                getline(fin, line);
                istringstream issCell(line);
                string dummy, cellName;
                issCell >> dummy >> cellName;
                Cell* cell = cellMap[cellName];
                net->addConnectedCell(cell);
                cell->addConnectedNet(net);
            }
        }
    }
}

// Debug printer
void printDebug(const unordered_map<string, LibCell*>& libCellMap,
                const unordered_map<string, Cell*>& cellMap,
                const unordered_map<string, Net*>& netMap,
                const Die* dieA,
                const Die* dieB) {

    cout << "=== LibCells ===" << endl;
    unordered_map<string, LibCell*>::const_iterator it1;
    for (it1 = libCellMap.begin(); it1 != libCellMap.end(); ++it1) {
        LibCell* lib = it1->second;
        cout << "LibCell: " << lib->name << endl;

        unordered_map<string, pair<int, int> >::const_iterator techIt;
        for (techIt = lib->techSize.begin(); techIt != lib->techSize.end(); ++techIt) {
            cout << "  Tech: " << techIt->first
                 << ", Width: " << techIt->second.first
                 << ", Height: " << techIt->second.second
                 << ", Area: " << lib->getArea(techIt->first) << endl;
        }
    }

    cout << "\n=== Cells ===" << endl;
    unordered_map<string, Cell*>::const_iterator it2;
    for (it2 = cellMap.begin(); it2 != cellMap.end(); ++it2) {
        Cell* cell = it2->second;
        cout << "Cell: " << cell->name << ", LibCell: " << cell->libCell->name << endl;
        cout << "  Area on " << dieA->tech << ": " << cell->getAreaOnTech(dieA->tech) << endl;
        cout << "  Area on " << dieB->tech << ": " << cell->getAreaOnTech(dieB->tech) << endl;

        cout << "  Connected nets: ";
        unordered_set<Net*>::const_iterator netIt;
        for (netIt = cell->connectedNets.begin(); netIt != cell->connectedNets.end(); ++netIt) {
            cout << (*netIt)->name << " ";
        }
        cout << endl;
    }

    cout << "\n=== Nets ===" << endl;
    unordered_map<string, Net*>::const_iterator it3;
    for (it3 = netMap.begin(); it3 != netMap.end(); ++it3) {
        Net* net = it3->second;
        cout << "Net: " << net->name << ", Weight: " << net->netWeight << ", Connected Cells: ";
        unordered_set<Cell*>::const_iterator cellIt;
        for (cellIt = net->connectedCells.begin(); cellIt != net->connectedCells.end(); ++cellIt) {
            cout << (*cellIt)->name << " ";
        }
        cout << endl;
    }

    cout << "\n=== Dies ===" << endl;
    cout << "DieA (" << dieA->tech << "), Usable Area: " << dieA->usableArea << endl;
    cout << "DieB (" << dieB->tech << "), Usable Area: " << dieB->usableArea << endl;
}
// 優化後的 initialPartition 函數
void initialPartition(unordered_map<string, Cell*>& cellMap, Die* dieA, Die* dieB, string mode) {
    // 使用 map 按照 diff 排序
    map<int, DoublyLinkedList> bucket;

    // 根據 diff 值建立桶
    for (auto& pair : cellMap) {
        Cell* cell = pair.second;
        bucket[cell->diff].addCell(cell); // 按照 diff 分配 cell
    }
    cout << "mode: " << mode << endl;
    // 分配 cell 到 DieA 或 DieB
    while (!bucket.empty()) {
        if(mode=="end"){
            
            auto it = bucket.end();
            --it;
            DLLNode* node = it->second.head;
            if (node) {
                // 取出 cell
                Cell* cell = node->cell;
                bool placed = false;
    
                // 嘗試將 cell 放置在 DieA 或 DieB 中
                if (dieB->addCell(cell)) placed = true;
                else if (dieA->addCell(cell)) placed = true;
    
                if (placed) {
                    // 移除 cell 並釋放桶中的節點
                    it->second.popFront();
    
                    // 如果該桶已經空了，則將其從 bucket 中移除
                    if (it->second.isEmpty()) {
                        bucket.erase(it);
                    }
                } else {
                    cerr << "[ERROR] 無法放置 Cell: " << cell->name << endl;
                    break;
                }
            }
        }else if(mode=="begin"){
            auto it = bucket.begin();
            DLLNode* node = it->second.head;
            if (node) {
                // 取出 cell
                Cell* cell = node->cell;
                bool placed = false;
    
                // 嘗試將 cell 放置在 DieA 或 DieB 中
                if (dieA->addCell(cell)) placed = true;
                else if (dieB->addCell(cell)) placed = true;
    
                if (placed) {
                    // 移除 cell 並釋放桶中的節點
                    it->second.popFront();
    
                    // 如果該桶已經空了，則將其從 bucket 中移除
                    if (it->second.isEmpty()) {
                        bucket.erase(it);
                    }
                } else {
                    cerr << "[ERROR] 無法放置 Cell: " << cell->name << endl;
                    break;
                }
            }
        }
        

        
    }
    bucket.clear();
}

void resetSimulation(unordered_map<string, Cell*>& cellMap, Die* dieA, Die* dieB, unordered_map<string, Net*>& netMap) {
    // 1. 清空 DieA 和 DieB 的 Cell 放置狀態
    dieA->placedCells.clear();
    dieA->usedArea = 0;
    dieB->placedCells.clear();
    dieB->usedArea = 0;

    // 2. 重置每個 Cell 的狀態
    for (auto& pair : cellMap) {
        Cell* cell = pair.second;
        cell->locked = false;  // 解鎖所有的 Cell
        cell->setCurrentDie(NULL);  // 清除 Cell 的當前 Die
        cell->gain = 0;  // 清空 gain
        cell->bucketNode = nullptr;
    }

    // 3. 重置每個 Net 中的 Cell 數量
    for (auto& pair : netMap) {
        Net* net = pair.second;
        net->numCellsInDieA = 0;
        net->numCellsInDieB = 0;
    }
}

// 計算 cut size
int computeCutSize(const unordered_map<string, Net*>& netMap) {
    int cutSize = 0;
    for (auto it = netMap.begin(); it != netMap.end(); ++it) {
        Net* net = it->second;
        if (net->numCellsInDieA > 0 && net->numCellsInDieB > 0) {
            cutSize += net->netWeight;
        }
    }
    return cutSize;
}

// 輸出初始分割資訊
void printPartitionSummary(const Die* dieA, const Die* dieB, const unordered_map<string, Net*>& netMap) {
    // 顯示 DieA 所有 Cell
    //cout << "\nCells in DieA:" << endl;
    //for (unordered_set<Cell*>::const_iterator it = dieA->placedCells.begin(); it != dieA->placedCells.end(); ++it) {
    //    cout << "  " << (*it)->name << endl;
    //}

    // 顯示 DieB 所有 Cell
    //cout << "\nCells in DieB:" << endl;
    //for (unordered_set<Cell*>::const_iterator it = dieB->placedCells.begin(); it != dieB->placedCells.end(); ++it) {
    //    cout << "  " << (*it)->name << endl;
    //}
    cout << "\n=== Partition Summary ===" << endl;
    cout << "DieA (" << dieA->tech << ") Used Area: " << dieA->usedArea << " / " << dieA->usableArea << endl;
    cout << "DieB (" << dieB->tech << ") Used Area: " << dieB->usedArea << " / " << dieB->usableArea << endl;
    cout << "Initial Cut Size: " << computeCutSize(netMap) << endl;
}

// FM 演算法
void FM_algorithm(std::unordered_map<std::string, Cell*>& cellMap, Die* dieA, Die* dieB, unordered_map<string, Net*>& netMap) {
    std::map<long long, DoublyLinkedList> bucket;

    // 計算每個 cell 的 gain 並將其加入對應的 bucket
    for (auto& pair : cellMap) {
        Cell* cell = pair.second;
        cell->calculateGain();
        bucket[cell->gain].addCell(cell);  // 按照 gain 分配 cell
    }

    // 分配 cell 到 DieA 或 DieB
    while (true) {
        bool found = false;
        Cell* bestCell = nullptr;
        long long selectedGain = LLONG_MIN;

        // 從最大的 gain 開始選擇
        for (auto it = bucket.rbegin(); it != bucket.rend(); ++it) {
            while (!it->second.isEmpty()) {
                Cell* candidate = it->second.popFront();
                if (!candidate->locked) {
                    bestCell = candidate;
                    selectedGain = it->first;
                    found = true;
                    //std::cout << "[DEBUG] Selected Cell: " << bestCell->name << " with Gain: " << selectedGain << std::endl;
                    break;
                }
            }
            if (found) break;
        }

        // 如果沒找到或沒有正的增益，終止演算法
        if (!found || selectedGain <= 0) {
            //std::cout << "[DEBUG] No more movable cells with positive gain. Stopping FM algorithm." << std::endl;
            break;
        }

        // 嘗試移動 cell
        Die* fromDie = bestCell->currentDie;
        Die* toDie = (fromDie == dieA) ? dieB : dieA;
        bool moved = toDie->addCell(bestCell);
        bestCell->locked = true;

        if (moved) {
            //std::cout << "[DEBUG] Moving Cell: " << bestCell->name << " to " << toDie->name << std::endl;
            fromDie->removeCell(bestCell);
            bestCell->setCurrentDie(toDie);

            std::unordered_set<Cell*> updated;

            // 更新所有與該 cell 相關的 net 中的 neighbor cells
            for (Net* net : bestCell->connectedNets) {
                for (Cell* neighbor : net->connectedCells) {
                    if (neighbor->locked || updated.count(neighbor)) continue;

                    // 先從 bucket 移除，然後更新增益，最後重新放回
                    //std::cout << "[DEBUG] Updating neighbor: " << neighbor->name << " with new gain" << std::endl;
                    bucket[neighbor->gain].removeCell(neighbor);
                    neighbor->calculateGain();
                    bucket[neighbor->gain].addCell(neighbor);
                    updated.insert(neighbor);
                }
            }
        } else {
            //std::cout << "[DEBUG] Failed to move Cell: " << bestCell->name << " due to area limit or other constraints." << std::endl;
        }
        //printPartitionSummary(dieA, dieB, netMap);
    }
    for (auto& pair : cellMap) {
        Cell* cell = pair.second;
        cell->locked=false;
    }
    bucket.clear();
}

void writeOutput(const string& out_path, Die* dieA, Die* dieB, unordered_map<string, Net*>& netMap, int &bestcutsize) {
    int cutSize = computeCutSize(netMap);
    if(cutSize < bestcutsize){
        bestcutsize = cutSize;
        ofstream fout(out_path);
        int cutSize = computeCutSize(netMap);
        vector<string> dieA_list, dieB_list;
    
        fout << "CutSize " << cutSize << "\n";
        fout << "DieA " << dieA->placedCells.size() << "\n";
        for (const auto& c : dieA->placedCells) fout << c->name << "\n";
        fout << "DieB " << dieB->placedCells.size() << "\n";
        for (const auto& c : dieB->placedCells) fout << c->name << "\n";
        fout.close();
    }
    else{
        cout << "cutsize > bestcutsize" << endl;
    }

}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        cerr << "Usage: ./hw2 input.txt output.out\n";
        return 1;
    }
    int n = 8;
    string mode = "begin";
    unordered_map<string, Tech> techMap;
    unordered_map<string, LibCell*> libCellMap;
    unordered_map<string, Cell*> cellMap;
    unordered_map<string, Net*> netMap;
    Die* dieA = NULL;
    Die* dieB = NULL;
    int bestcutsize = 999999;
    int dieWidth = 0, dieHeight = 0;
    cout << "input" << endl;
    parseInput(argv[1], techMap, libCellMap, cellMap, netMap, dieA, dieB, dieWidth, dieHeight);
    //printDebug(libCellMap, cellMap, netMap, dieA, dieB);
    
    
    for( int i = 1; i <= n; i = i + 1 )
    {
        if(i!=1){
            cout << "reset" << endl;
            resetSimulation(cellMap, dieA, dieB, netMap);
        }
        cout << "init part" << endl;
        initialPartition(cellMap, dieA, dieB, mode);
        printPartitionSummary(dieA, dieB, netMap);
        // 執行FM算法來改善分割
        cout << "FM1" << endl;
        FM_algorithm(cellMap, dieA, dieB, netMap);
        printPartitionSummary(dieA, dieB, netMap);
        cout << "FM2" << endl;
        FM_algorithm(cellMap, dieA, dieB, netMap);
        printPartitionSummary(dieA, dieB, netMap);
        cout << "FM3" << endl;
        FM_algorithm(cellMap, dieA, dieB, netMap);
        printPartitionSummary(dieA, dieB, netMap);
        cout << "FM4" << endl;
        FM_algorithm(cellMap, dieA, dieB, netMap);
        printPartitionSummary(dieA, dieB, netMap);
        cout << "FM5" << endl;
        FM_algorithm(cellMap, dieA, dieB, netMap);
        printPartitionSummary(dieA, dieB, netMap);
        writeOutput(argv[2], dieA, dieB, netMap, bestcutsize);    
        cout << "bestcutsize: " << bestcutsize << endl;
        if(i==4){
            mode = "end";
        }
    }

    // 清理記憶體
    unordered_map<string, LibCell*>::iterator itLib;
    for (itLib = libCellMap.begin(); itLib != libCellMap.end(); ++itLib)
        delete itLib->second;

    unordered_map<string, Cell*>::iterator itCell;
    for (itCell = cellMap.begin(); itCell != cellMap.end(); ++itCell)
        delete itCell->second;

    unordered_map<string, Net*>::iterator itNet;
    for (itNet = netMap.begin(); itNet != netMap.end(); ++itNet)
        delete itNet->second;

    delete dieA;
    delete dieB;
    return 0;
}

