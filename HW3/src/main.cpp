// 改良初始 floorplan：依據與 pad 連接數量 + 最長邊長排序 + 依列從左往右擺放（超過 side 換列）
#include <iostream>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <limits>
#include <ctime>
#include <stack>
#include <set>
#include <chrono> 
#include <functional>

using namespace std;

struct HardBlock {
    bool placed = false;
    string name;
    int width, height;
    int x = 0, y = 0;
    bool rotated = false;
    int padConnection = 0;

    HardBlock() {}
    HardBlock(string n, int w, int h) : name(n), width(w), height(h) {}

    int centerX() const { return x + width / 2; }
    int centerY() const { return y + height / 2; }
    int right() const { return x + width; }
    int top() const { return y + height; }
    int maxSide() const { return max(width, height); }
};


struct Pad {
    string name;
    int x, y;
    Pad() {}
    Pad(string n, int x, int y) : name(n), x(x), y(y) {}
};

struct Net {
    string name;
    vector<string> pins;
    Net() {}
    Net(string n) : name(n) {}
};



// 解析輸入檔案的函數，根據每一段的數量解析內容
void parseInput(const string& filename,
                unordered_map<string, HardBlock>& hardBlockMap,
                unordered_map<string, Pad>& padMap,
                unordered_map<string, Net>& netMap) {
    ifstream fin(filename.c_str());
    string line;

    // 解析 HardBlocks
    while (getline(fin, line)) {
        if (line.empty() || line[0] == '#') continue;  // 跳過空行或註解行
		istringstream iss(line);
		string keyword;
		string dummy;
        iss >> keyword;
        // 找到 NumHardBlocks 並解析
        if (keyword == "NumHardBlocks") {
            int numHardBlocks;
            iss >> numHardBlocks;
            // 解析 HardBlock 數據
            for (int i = 0; i < numHardBlocks; ++i) {
                getline(fin, line);
                istringstream ss(line);
                string name;
                int width, height;
                ss >> dummy >> name >> width >> height;
                hardBlockMap[name] = HardBlock(name, width, height);
            }
        } else if (keyword == "NumPads") {
        	int numPads;
            iss >> numPads;
            for (int i = 0; i < numPads; ++i) {
                getline(fin, line);
                istringstream ss(line);
                string name;
                int x, y;
                ss >> dummy >> name >> x >> y;
                padMap[name] = Pad(name, x, y);
            }
		} else if (keyword == "NumNets"){
			int numNets;
            iss >> numNets;
            for (int i = 0; i < numNets; ++i) {
                getline(fin, line);
                istringstream ss(line);
                string netName;
                int numPins;
                ss >> dummy >> netName >> numPins;
                netMap[netName] = Net(netName);

                for (int j = 0; j < numPins; ++j) {
                    getline(fin, line);
                    istringstream ss(line);
                	string pinName;
                	string pin;
                	ss >> pinName >> pin;
                    netMap[netName].pins.push_back(pin);
                }
            }
		}
    }
}

bool isOverlap(const HardBlock& a, const HardBlock& b) {
    return !(a.right() <= b.x || b.right() <= a.x || a.top() <= b.y || b.top() <= a.y);
}

bool isLegalPlacement(const vector<HardBlock>& placed, const HardBlock& candidate, int side, int limit_height) {
    if (candidate.right() > side || candidate.top() > limit_height) return false;
    for (size_t i = 0; i < placed.size(); ++i) {
        if (isOverlap(placed[i], candidate)) return false;
    }
    return true;
}

int placeRow(vector<HardBlock>& blocks, vector<HardBlock>& placed, unordered_map<string, HardBlock>& blockMap,
             int& x_cursor, int& y_cursor, int side, int limit_height) {
    //cout << "[Debug] Begin new row at y = " << y_cursor << ", limit_height = " << limit_height << endl;
    int row_height = 0;
    size_t i = 0;
    while (i < blocks.size()) {
        if (blocks[i].placed || blocks[i].height > limit_height) {
            ++i;
            continue;
        }
        HardBlock& tryBlk = blocks[i];
        tryBlk.x = x_cursor;
        tryBlk.y = y_cursor;

        if (x_cursor + tryBlk.width > side || !isLegalPlacement(placed, tryBlk, side, limit_height)) {
            //cout << "[Debug] Skip block " << tryBlk.name << " at x = " << x_cursor << ", not legal or out of bounds" << endl;
            ++i;
            continue;
        }

        //cout << "[Debug] Placed block " << tryBlk.name << " at (" << tryBlk.x << ", " << tryBlk.y << ") size=" << tryBlk.width << "x" << tryBlk.height << (tryBlk.rotated ? " [rotated]" : "") << endl;
        blocks[i] = tryBlk;
        blocks[i].placed = true;
		placed.push_back(blocks[i]);
        blockMap[blocks[i].name] = blocks[i];
        if (tryBlk.height > row_height) row_height = tryBlk.height;

        // 補縫：在上方空間從左往右塞
        int fill_y = tryBlk.y + tryBlk.height;
        int fill_x = tryBlk.x;
        int remaining_height = row_height - tryBlk.height;
        if (remaining_height > 5){
        	placeRow(blocks, placed, blockMap, fill_x, fill_y, side, fill_y + remaining_height);
		}
        x_cursor += tryBlk.width;
        ++i;
    }
    y_cursor += row_height;
    x_cursor = 0;
    return row_height;
}

void generateInitialFloorplan(unordered_map<string, HardBlock>& blockMap,
                              const unordered_map<string, Pad>& padMap,
                              const unordered_map<string, Net>& netMap,
                              double deadSpaceRatio) {
    unordered_map<string, HardBlock>::iterator it;

    vector<HardBlock> blocks;
    for (it = blockMap.begin(); it != blockMap.end(); ++it) blocks.push_back(it->second);
    sort(blocks.begin(), blocks.end(), [](const HardBlock& a, const HardBlock& b) {
        return a.height > b.height;
    });

    int totalArea = 0;
    for (size_t i = 0; i < blocks.size(); ++i) {
    	totalArea += blocks[i].width * blocks[i].height;

	}
    int side = static_cast<int>(sqrt(totalArea * (1 + deadSpaceRatio)));
	
    vector<HardBlock> placed;
    int y_cursor = 0;
    int x_cursor = 0;
	int limit_height = 0;
    while (true) {
        for (size_t i = 0; i < blocks.size(); ++i) {
            if (!blocks[i].placed) {
                limit_height += blocks[i].height;
                break;
            }
        }
        limit_height = min(limit_height, side);
        size_t prevPlaced = placed.size();
        placeRow(blocks, placed, blockMap, x_cursor, y_cursor, side, limit_height);
        if (placed.size() == prevPlaced) break;
    }

    //cout << "[Debug] Finished placement: " << placed.size() << " blocks placed within side = " << side << endl;
}




int computeHPWL(const vector<HardBlock>& blockList,
                const unordered_map<string, int>& nameToIndex,
                const unordered_map<string, Pad>& padMap,
                const unordered_map<string, Net>& netMap) {
    int total = 0;
    for (unordered_map<string, Net>::const_iterator it = netMap.begin(); it != netMap.end(); ++it) {
        const vector<string>& pins = it->second.pins;
        int minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
        for (size_t i = 0; i < pins.size(); ++i) {
            const string& p = pins[i];
            unordered_map<string, Pad>::const_iterator pit = padMap.find(p);
            if (pit != padMap.end()) {
                minX = min(minX, pit->second.x);
                maxX = max(maxX, pit->second.x);
                minY = min(minY, pit->second.y);
                maxY = max(maxY, pit->second.y);
                continue;
            }
            unordered_map<string, int>::const_iterator bit = nameToIndex.find(p);
            if (bit != nameToIndex.end()) {
                const HardBlock& blk = blockList[bit->second];
                int cx = blk.x + blk.width / 2;
                int cy = blk.y + blk.height / 2;
                minX = min(minX, cx);
                maxX = max(maxX, cx);
                minY = min(minY, cy);
                maxY = max(maxY, cy);
            }
        }
        total += (maxX - minX) + (maxY - minY);
    }
    return total;
}


// === Write SA Output to File ===
void writeOutput(const string& filename,
                 const vector<HardBlock>& blockList,
                 int wirelength) {
    ofstream fout(filename.c_str());
    if (!fout) {
        cerr << "[Error] Cannot open output file." << endl;
        return;
    }

    fout << "Wirelength " << wirelength << "\n\n";
    fout << "NumHardBlocks " << blockList.size() << "\n";

    for (size_t i = 0; i < blockList.size(); ++i) {
        const HardBlock& b = blockList[i];
        fout << b.name << " " << b.x << " " << b.y << " " << (b.rotated ? 1 : 0) << "\n";
    }

    fout.close();
    cout << "[Debug] Output written to " << filename << endl;
}
// Step 1: 定義輸出結構
enum CutType { H, V };

struct SlicingNode {
    bool isLeaf;
    string name;
    CutType cut;
    SlicingNode* left;
    SlicingNode* right;
    SlicingNode(string n) : isLeaf(true), name(n), left(nullptr), right(nullptr) {}
    SlicingNode(CutType c, SlicingNode* l, SlicingNode* r) : isLeaf(false), cut(c), left(l), right(r) {}
};

// Step 2: 轉換 unordered_map -> vector
vector<HardBlock> toBlockList(const unordered_map<string, HardBlock>& blockMap) {
    vector<HardBlock> blocks;
    for (unordered_map<string, HardBlock>::const_iterator it = blockMap.begin(); it != blockMap.end(); ++it) {
        blocks.push_back(it->second);
    }
    return blocks;
}
bool blockCrossesLine(const HardBlock& b, CutType cut, int line) {
    if (cut == V) return b.x < line && b.right() > line;
    else         return b.y < line && b.top() > line;
}
// Step 3: 嘗試找到一條合法切割線，將 block 分為左右或上下兩群
bool splitBlocks(const vector<HardBlock>& blocks, CutType& cut, vector<HardBlock>& g1, vector<HardBlock>& g2, int side) {
    for (int axis = 0; axis < 2; ++axis) {
	    CutType tryCut = axis == 0 ? V : H;
	    for (int line = 1; line < side; ++line) {
	        vector<HardBlock> left, right;
	        bool illegal = false;
	
	        for (size_t i = 0; i < blocks.size(); ++i) {
	            const HardBlock& b = blocks[i];
	
	            if (blockCrossesLine(b, tryCut, line)) {
	                illegal = true;
	                break; // ? 被切開了
	            }
	
	            if (tryCut == V) {
	                if (b.right() <= line) left.push_back(b);
	                else if (b.x >= line)  right.push_back(b);
	            } else {
	                if (b.top() <= line) left.push_back(b);
	                else if (b.y >= line) right.push_back(b);
	            }
	        }
	
	        if (illegal) continue; // ? skip this line
	
	        if (!left.empty() && !right.empty()) {
	            bool hasOverlap = false;
	            for (size_t i = 0; i < left.size() && !hasOverlap; ++i)
	                for (size_t j = 0; j < right.size() && !hasOverlap; ++j)
	                    if (isOverlap(left[i], right[j])) hasOverlap = true;
	
	            if (!hasOverlap) {
	                cut = tryCut;
	                g1 = left;
	                g2 = right;
	                return true;
	            }
	        }
	    }
	}
    return false;
}

// Step 4: 遞迴建構 slicing tree
SlicingNode* buildSlicingTree(const vector<HardBlock>& blocks, int side) {
    if (blocks.size() == 1)
        return new SlicingNode(blocks[0].name);

    CutType cut;
    vector<HardBlock> g1, g2;
    if (splitBlocks(blocks, cut, g1, g2, side)) {
        return new SlicingNode(cut, buildSlicingTree(g1, side), buildSlicingTree(g2, side));
    }
    return NULL;
}
void deleteTree(SlicingNode* node) {
    if (!node) return;
    deleteTree(node->left);
    deleteTree(node->right);
    delete node;
}
// Step 5: Postorder 轉 Polish Expression
void getPolishExpression(SlicingNode* node, vector<string>& expr) {
    if (!node) return;
    if (node->isLeaf) {
        expr.push_back(node->name);
    } else {
        getPolishExpression(node->left, expr);
        getPolishExpression(node->right, expr);
        expr.push_back(node->cut == V ? "V" : "H");
    }
}
// === Polish Expression to Slicing Tree ===
SlicingNode* parsePolishToTree(const vector<string>& polish) {
    stack<SlicingNode*> stk;
    for (size_t i = 0; i < polish.size(); ++i) {
        const string& token = polish[i];
        if (token == "H" || token == "V") {
            if (stk.size() < 2) return NULL;
            SlicingNode* right = stk.top(); stk.pop();
            SlicingNode* left = stk.top(); stk.pop();
            CutType cut = (token == "H") ? H : V;
            stk.push(new SlicingNode(cut, left, right));
        } else {
            stk.push(new SlicingNode(token));
        }
    }
    return stk.empty() ? NULL : stk.top();
}
// === NPE perturbation operations ===

// M1: Swap two adjacent operands
bool M1_swapOperands(vector<string>& expr) {
    vector<int> operandPos;
    for (size_t i = 0; i < expr.size(); ++i)
        if (expr[i] != "H" && expr[i] != "V") operandPos.push_back(i);

    if (operandPos.size() < 2) return false;
    int idx = rand() % (operandPos.size() - 1);
    swap(expr[operandPos[idx]], expr[operandPos[idx + 1]]);
    return true;
}

// M2: Complement a chain of H/V operators
bool M2_complementChain(vector<string>& expr) {
    for (size_t i = 0; i + 1 < expr.size(); ++i) {
        if ((expr[i] == "H" || expr[i] == "V") && expr[i] != expr[i + 1]) {
            string start = expr[i];
            size_t j = i;
            while (j < expr.size() && (expr[j] == "H" || expr[j] == "V")) {
                expr[j] = (expr[j] == "H" ? "V" : "H");
                ++j;
                if (j < expr.size() && expr[j] == start) break;
            }
            return true;
        }
    }
    return false;
}

// M3: Swap adjacent operand/operator if legal
bool isValidPolish(const vector<string>& expr) {
    int operands = 0, operators = 0;
    for (size_t i = 0; i < expr.size(); ++i) {
        if (expr[i] == "H" || expr[i] == "V") ++operators;
        else ++operands;
        if (operators >= operands) return false;
    }
    return operands == operators + 1;
}

bool M3_swapOpOperand(vector<string>& expr) {
    for (size_t i = 0; i + 1 < expr.size(); ++i) {
        if ((expr[i] != "H" && expr[i] != "V") && (expr[i + 1] == "H" || expr[i + 1] == "V")) {
            swap(expr[i], expr[i + 1]);
            if (isValidPolish(expr)) return true;
            else swap(expr[i], expr[i + 1]); // restore
        }
    }
    return false;
}

bool M4_swapRow(vector<string>& polishExpr) {
    // 1. 將 Polish Expression 轉成 Slicing Tree
    SlicingNode* root = parsePolishToTree(polishExpr);
    if (!root) return false;

    // 2. 收集所有水平切割的節點
    vector<SlicingNode*> hNodes;
    function<void(SlicingNode*)> collectH = [&](SlicingNode* node) {
        if (!node || node->isLeaf) return;
        if (node->cut == H) hNodes.push_back(node);
        collectH(node->left);
        collectH(node->right);
    };
    collectH(root);

    if (hNodes.empty()) return false;

    // 3. 隨機選一個 H 節點並交換其左右子樹
    SlicingNode* target = hNodes[rand() % hNodes.size()];
    swap(target->left, target->right);

    // 4. 將修改後的 Slicing Tree 再轉回 Polish Expression
    polishExpr.clear();
    getPolishExpression(root, polishExpr);
    deleteTree(root);
    return true;
}
// M5: Swap two random blocks (operands) in Polish Expression
bool M5_swapTwoBlocks(vector<string>& expr) {
    vector<int> operandPos;
    for (size_t i = 0; i < expr.size(); ++i) {
        if (expr[i] != "H" && expr[i] != "V") {
            operandPos.push_back(i);
        }
    }
    if (operandPos.size() < 2) return false;

    int i = rand() % operandPos.size();
    int j = rand() % operandPos.size();
    while (j == i) j = rand() % operandPos.size();  // 保證不同

    swap(expr[operandPos[i]], expr[operandPos[j]]);
    return true;
}


// === Layout Evaluation from Slicing Tree (optimized with vector) ===
struct LayoutResult {
    int width = 0, height = 0;
    bool legal = true;
};

LayoutResult layoutFromTree(SlicingNode* node,
                             vector<HardBlock>& blockList,
                             const unordered_map<string, int>& nameToIndex,
                             int x = 0, int y = 0) {
    LayoutResult res;
    if (!node) {
        res.legal = false;
        return res;
    }
    if (node->isLeaf) {
        unordered_map<string, int>::const_iterator it = nameToIndex.find(node->name);
        if (it == nameToIndex.end()) {
            res.legal = false;
            return res;
        }
        HardBlock& b = blockList[it->second];
        b.x = x;
        b.y = y;
        res.width = b.width;
        res.height = b.height;
        return res;
    }
    LayoutResult left = layoutFromTree(node->left, blockList, nameToIndex, x, y);
    if (!left.legal) { res.legal = false; return res; }

    LayoutResult right;
    if (node->cut == V)
        right = layoutFromTree(node->right, blockList, nameToIndex, x + left.width, y);
    else
        right = layoutFromTree(node->right, blockList, nameToIndex, x, y + left.height);

    if (!right.legal) { res.legal = false; return res; }

    if (node->cut == V) {
        res.width = left.width + right.width;
        res.height = max(left.height, right.height);
    } else {
        res.width = max(left.width, right.width);
        res.height = left.height + right.height;
    }
    return res;
}

// === Simulated Annealing using NPE (multi-start version, GCC compatible) ===
void simulatedAnnealingNPE(vector<string>& initialPolish,
                            const unordered_map<string, Pad>& padMap,
                            const unordered_map<string, Net>& netMap,
                            vector<HardBlock>& finalBestBlockList,
                            const unordered_map<string, int>& nameToIndex,
                            int side,
                            int maxIter = 2000,
                            double lambda = 0.9,
                            double initialTemp = 1000.0,
                            double frozenTemp = 1e-3) {

    srand(time(0));
    double T = initialTemp;
    double globalBestCost = 1e20;
    vector<string> globalBestPolish;

    vector<string> polish = initialPolish;
    vector<HardBlock> blockList = finalBestBlockList;
    double cost = 1e20;

    // 初始成本評估
    {
        SlicingNode* root = parsePolishToTree(polish);
        if (root) {
            LayoutResult layout = layoutFromTree(root, blockList, nameToIndex);
            if (layout.legal && layout.width <= side && layout.height <= side)
                cost = computeHPWL(blockList, nameToIndex, padMap, netMap);
        }
    }

    vector<string> bestPolish = polish;
    vector<HardBlock> bestBlockList = blockList;
    double bestCost = cost;

    int n = finalBestBlockList.size();
    int iteration = 0;

    while (T > frozenTemp && iteration < maxIter) {
        for (int i = 0; i < 10 * n; ++i) {
            vector<string> newPolish = polish;
            vector<HardBlock> tmpList = blockList;
            bool success = false;
            int op = rand() % 3;
            if (op == 0) success = M1_swapOperands(newPolish);
            //else if (op == 1) success = M2_complementChain(newPolish);
            //else if (op == 2) success = M3_swapOpOperand(newPolish);
            else if (op == 1) success = M4_swapRow(newPolish);
            else if (op == 2) success = M5_swapTwoBlocks(newPolish);
			
            if (!success || !isValidPolish(newPolish)) continue;

            SlicingNode* root = parsePolishToTree(newPolish);
            if (!root) continue;

            LayoutResult layout = layoutFromTree(root, tmpList, nameToIndex);
            deleteTree(root);
            if (!layout.legal || layout.width > side || layout.height > side) continue;

            double newCost = computeHPWL(tmpList, nameToIndex, padMap, netMap);
            double delta = newCost - cost;

            if (delta < 0 || exp(-delta / T) > (double)rand() / RAND_MAX) {
                polish = newPolish;
                blockList = tmpList;
                cost = newCost;

                if (cost < bestCost) {
                    bestCost = cost;
                    bestPolish = polish;
                    bestBlockList = blockList;
                }
            }
        }

        iteration++;
        T *= lambda;  // 降溫
    }

    if (bestCost < globalBestCost) {
        globalBestCost = bestCost;
        globalBestPolish = bestPolish;
        finalBestBlockList = bestBlockList;
    }

    cout << "[SA-NPE-Cooling] Done. Best HPWL = " << globalBestCost << endl;
}

int main(int argc, char* argv[]) {
    	if (argc != 4) {
        	cerr << "Usage: ./hw3 input.txt output.out dead_space_ratio\n";
        	return 1;
    	}
    	string inputFile = argv[1];
    	string outputFile = argv[2];
    	double deadSpaceRatio = atof(argv[3]);
    	unordered_map<string, HardBlock> hardBlockMap;
    	unordered_map<string, Pad> padMap;
    	unordered_map<string, Net> netMap;

    	// 解析輸入檔案
    	parseInput(inputFile, hardBlockMap, padMap, netMap);
    	generateInitialFloorplan(hardBlockMap, padMap, netMap, deadSpaceRatio);
	int totalArea = 0;
	for (auto& pair : hardBlockMap) {
    	const HardBlock& block = pair.second;
    	totalArea += block.width * block.height;
	}
	int side = static_cast<int>(sqrt(totalArea * (1 + deadSpaceRatio)));
	vector<HardBlock> initialBlockList;
	unordered_map<string, int> nameToIndex;
	
	int idx = 0;
	for (unordered_map<string, HardBlock>::iterator it = hardBlockMap.begin(); it != hardBlockMap.end(); ++it) {
	    nameToIndex[it->first] = idx;
	    initialBlockList.push_back(it->second);
	    ++idx;
	}
	vector<HardBlock> placed = toBlockList(hardBlockMap);
	SlicingNode* root = buildSlicingTree(placed, side);

	vector<string> polishExpr;
	getPolishExpression(root, polishExpr);
	deleteTree(root);
	//SA
    	vector<HardBlock> bestBlockList = initialBlockList;
	simulatedAnnealingNPE(polishExpr, padMap, netMap, bestBlockList, nameToIndex, side);	
    	int hpwl = computeHPWL(bestBlockList, nameToIndex, padMap, netMap);
    	writeOutput(outputFile, bestBlockList, hpwl);

    	return 0;
}

