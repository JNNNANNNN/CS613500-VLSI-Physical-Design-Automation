// main.cpp
#include <cstdint>
#include <climits>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <vector>
#include <unordered_map>
#include <functional> 
#include <unordered_set>
#include <algorithm>
#include <cstdlib> 
#include <random>
#include <cmath>
#include <tuple>
#include <cassert>
#include "BStarTree/BStarTree.hpp"

using namespace std;

//------------------------------------------
// 硬區塊與對稱群組定義
//------------------------------------------
struct HardBlock {
    string name;
    int width, height;
    int x = 0, y = 0;
    bool rotated = false;
    HardBlock() = default;
    HardBlock(const string& n, int w, int h)
      : name(n), width(w), height(h) {}
};

struct SymPair { string name1, name2; };
struct SymSelf { string name; };
struct SymGroup {
    string groupName;
    vector<SymPair> symPairs;
    vector<SymSelf> symSelfs;
};

//------------------------------------------
// 解析輸入檔
//------------------------------------------
void ParseInput(const string& filename,
                map<string, HardBlock>& hardMap,
                vector<SymGroup>& symGroups) {
    ifstream fin(filename);
    if (!fin) {
        cerr << "無法開啟 " << filename << endl;
        exit(1);
    }
    string line, kw;
    while (getline(fin, line)) {
        if (line.empty() || line[0]=='#' || line[0]=='/') continue;
        istringstream iss(line);
        iss >> kw;
        if (kw=="NumHardBlocks") {
            int N; iss>>N;
            for (int i=0;i<N;i++){
                getline(fin,line);
                istringstream ss(line);
                string dummy, name; int w,h;
                ss>>dummy>>name>>w>>h;
                hardMap[name] = HardBlock(name,w,h);
            }
        }
        else if (kw=="NumSymGroups") {
            int M; iss>>M;
            for (int gi=0;gi<M;gi++){
                getline(fin,line);
                istringstream sg(line);
                string gkw,gname; int gsz;
                sg>>gkw>>gname>>gsz;
                SymGroup G; G.groupName = gname;
                for (int i=0;i<gsz;i++){
                    getline(fin,line);
                    istringstream ss(line);
                    string t; ss>>t;
                    if (t=="SymPair") {
                        SymPair sp; ss>>sp.name1>>sp.name2;
                        G.symPairs.push_back(sp);
                    } else if (t=="SymSelf") {
                        SymSelf sf; ss>>sf.name;
                        G.symSelfs.push_back(sf);
                    }
                }
                symGroups.push_back(G);
            }
        }
    }
}

//------------------------------------------
// 用於分層打包的節點
//------------------------------------------
struct BlockNode {
    string name;
    int width, height;
    int relX = 0, relY = 0;  // 在島內的相對座標
    bool rotated = false;
    BlockNode *left = nullptr, *right = nullptr;
    BlockNode(const string& n="", int w=0, int h=0)
      : name(n), width(w), height(h) {}
};

//------------------------------------------
// ASF-B*-Tree 結構
//------------------------------------------
class ASFSubtree {
public:
    BlockNode* root = nullptr;
    // 將代表元對稱對(rep)與自對稱(self)分開儲存
    std::vector<BlockNode*> pairReps;
    std::vector<BlockNode*> selfReps;
    std::vector<BlockNode*> representatives;
    std::vector<SymPair>    symPairs;
    std::vector<SymSelf>    symSelfs;
    int symmetryAxisCoord = 0;  // 對稱軸座標，以 V 為例

    // 通用 build: 依順序串聯 representatives
    void buildASF(const std::vector<BlockNode*>& reps) {
        representatives = reps;
        if (reps.empty()) return;
        root = reps[0];
        // 以單鏈串接方式建立 tree
        for (size_t i = 1; i < reps.size(); ++i) {
            reps[i-1]->left = reps[i];
            reps[i-1]->right = nullptr;
        }
        reps.back()->left = nullptr;
        reps.back()->right = nullptr;
    }

    // 以 pairReps + selfReps 建立最終序列
    void buildFromPairsAndSelfs() {
        std::vector<BlockNode*> repsAll = pairReps;
        repsAll.insert(repsAll.end(), selfReps.begin(), selfReps.end());
        buildASF(repsAll);
    }

    void assignAxis(int coord) {
        symmetryAxisCoord = coord;
    }
};

//------------------------------------------
// 建立 ASFSubtree (一組對稱群)
//------------------------------------------
ASFSubtree* makeASF(
    const std::vector<std::pair<BlockNode*,BlockNode*>>& pairs,
    const std::vector<BlockNode*>&                         selfs
) {
    ASFSubtree* A = new ASFSubtree();
    // 將 SymPair 代表元填入 pairReps
    for (auto& p : pairs) {
        A->pairReps.push_back(p.second);
    }
    // 將 SymSelf 填入 selfReps
    for (auto* s : selfs) {
        A->selfReps.push_back(s);
    }

    A->assignAxis(0);
    // 建立最終 representatives 並串成樹
    A->buildFromPairsAndSelfs();
    return A;
}

//------------------------------------------
// HB*-Tree 結構
//------------------------------------------
struct HBNode {
    BlockNode* blk = nullptr;
    bool isIsland = false;         // ? 是否為 Island Block
    HBNode* left = nullptr;
    HBNode* right = nullptr;

    HBNode(BlockNode* b, bool isIslandBlock = false)
        : blk(b), isIsland(isIslandBlock) {}
};

//------------------------------------------
// 建立 HB*-Tree
//------------------------------------------
HBNode* buildHB(const vector<BlockNode*>& islandBlocks,
                const vector<BlockNode*>& otherBlocks) {
    vector<HBNode*> all;
    for (auto* b : islandBlocks)
        all.push_back(new HBNode(b, true));   // ? isIsland = true
    for (auto* b : otherBlocks)
        all.push_back(new HBNode(b, false));  // ? isIsland = false

    if (all.empty()) return nullptr;

    HBNode* root = all[0], *cur = root;
    for (size_t i = 1; i < all.size(); i++) {
        cur->left = all[i];
        cur = cur->left;
    }

    return root;
}



//------------------------------------------
// Pack ASFSubtree → Island BlockNode
//------------------------------------------
BlockNode* buildOptimizedIsland(ASFSubtree* A, int L = 500, double T0 = 100, double Tmin = 1e-3, double alpha = 0.95) {
    auto& reps = A->representatives;
    int N = reps.size();

    mt19937_64 rng(random_device{}());
    uniform_real_distribution<double> uni(0.0, 1.0);

    vector<Node<int64_t>*> bestNodes;
    vector<Node<int64_t>*> bestPre;
    vector<Node<int64_t>*> bestIn;
    int64_t bestArea = INT64_MAX;

    double T = T0;
    while (T > Tmin) {
        for (int i = 0; i < L; ++i) {
            // 建立 nodes[]
            vector<Node<int64_t>*> nodes;
            for (int j = 0; j < N; ++j) {
                Node<int64_t>* n = new Node<int64_t>();
                n->width = reps[j]->width;
                n->height = reps[j]->height;
                n->name = reps[j]->name;
                if (rng() % 2) {
                	swap(n->width, n->height);
                	n->rotated=true;
				}
                nodes.push_back(n);
            }

	    // 產生 pre/in：保證所有 SymSelf 節點在最上方
	    std::vector<Node<int64_t>*> selfNodes, otherNodes;
	    selfNodes.reserve(A->selfReps.size());
	    otherNodes.reserve(nodes.size() - A->selfReps.size());

	    // 分類
	    for (auto* n : nodes) {
    	    	// 如果 n->name 在 A->selfReps 裡，就當作 SymSelf
    	    	bool isSelf = false;
    		for (auto* b : A->selfReps) {
        		if (b->name == n->name) { isSelf = true; break; }
    		}
    		if (isSelf) selfNodes.push_back(n);
    		else         otherNodes.push_back(n);
	    }

// 隨機打亂只有 SymPair 那一群
	std::shuffle(otherNodes.begin(), otherNodes.end(), rng);

	// 組 pre：先全放 SymSelf，再放上面打亂好的其它節點
	std::vector<Node<int64_t>*> pre;
	pre.reserve(nodes.size());
	pre.insert(pre.end(), selfNodes.begin(), selfNodes.end());
	pre.insert(pre.end(), otherNodes.begin(), otherNodes.end());

	// in 同理
	std::shuffle(otherNodes.begin(), otherNodes.end(), rng);
	std::vector<Node<int64_t>*> in;
	in.reserve(nodes.size());
	in.insert(in.end(), selfNodes.begin(), selfNodes.end());
	in.insert(in.end(), otherNodes.begin(), otherNodes.end());

            BStarTree<int64_t> bst;
            bst.buildTree(pre, in);
            bst.setPosition();

            int maxX = 0, maxY = 0;
            for (auto* n : pre) {
                maxX = max(maxX, int(n->x + n->width));
                maxY = max(maxY, int(n->y + n->height));
            }
            int64_t area = int64_t(maxX) * maxY;
			double ratio        = double(maxX) / double(maxY);          // 長寬比
			double aspectPenalty = abs(ratio - 1.0);         // 偏離 1 的幅度
			int64_t cost        = int64_t(area + 100 * aspectPenalty);
            int64_t delta = cost - bestArea;
            if (delta <= 0 || exp(-delta / T) > uni(rng)) {
                if (cost <= bestArea) {
                    bestArea = cost;

                    for (auto* n : bestNodes) delete n;
                    bestNodes.clear();
                    bestPre.clear();
                    bestIn.clear();

                    for (auto* n : nodes)
                        bestNodes.push_back(new Node<int64_t>(*n));

                    for (auto* n : pre) {
                        int idx = distance(nodes.begin(), find(nodes.begin(), nodes.end(), n));
                        bestPre.push_back(bestNodes[idx]);
                    }
                    for (auto* n : in) {
                        int idx = distance(nodes.begin(), find(nodes.begin(), nodes.end(), n));
                        bestIn.push_back(bestNodes[idx]);
                    }
                }
            }

            for (auto* n : nodes) delete n;
        }
        T *= alpha;
    }

    // === 最佳 pre/in → 設定代表元 relX/relY
    BStarTree<int64_t> bst;
    bst.buildTree(bestPre, bestIn);
    bst.setPosition();
    int axis = 0;
    for (auto* n : bestPre)
        axis = max(axis, int(n->x + n->width));
    A->symmetryAxisCoord = axis;

    for (int i = 0; i < N; ++i) {
	    BlockNode* r = reps[i];
	    Node<int64_t>* n = nullptr;
	
	    // 根據 name 查找對應的 Node
	    for (auto* node : bestPre) {
	        if (node->name == r->name) {
	            n = node;
	            break;
	        }
	    }
	
	    // 確保我們找到了對應的 Node
	    if (!n) {
	        cerr << "Error: Node with name " << r->name << " not found!" << endl;
	        continue;  // 如果沒有找到對應的 Node，跳過該 BlockNode
	    }
	
	    // 判斷是否有旋轉（寬高不同表示旋轉）
	
	
	    // 更新 BlockNode 的寬高
	    r->width  = n->width;
	    r->height = n->height;
	    r->rotated = n ->rotated;
	    r->relY = int(n->y);  // 更新 Y 位置
	
	    // 判斷是否為 SymSelf
	    bool isSelf = false;
	    for (auto& s : A->symSelfs) {
	        if (s.name == r->name) {
	            isSelf = true;
	            break;
	        }
	    }
	
	    // 根據是否為 SymSelf 更新 X 位置
	    if (isSelf) {
	        r->relX = axis - r->width / 2;
	    } else {
	        r->relX = int(n->x) + A->symmetryAxisCoord;  // 基於 symmetryAxisCoord
	    }
	}

    // 釋放最佳 nodes
    for (auto* n : bestNodes) delete n;

    // === 建立對應 Island BlockNode（bounding box）
    int maxY = 0;
    for (auto* r : reps)
        maxY = max(maxY, r->relY + r->height);
    int w = axis * 2;
    int h = maxY;

    string nm = "ISL_" + to_string((intptr_t)A);

    return new BlockNode(nm, w, h);
}

//------------------------------------------
// 初始放置：轉成 BlockNode & HB*-Tree
//------------------------------------------
HBNode* InitialPlacement(
    const map<string,HardBlock>& hardMap,
    const vector<SymGroup>&      symGroups,
    vector<BlockNode*>&         outIslands,
    unordered_map<string, ASFSubtree*>& islMap
) {
    // 1. 用 hardMap 建立所有 BlockNode
    unordered_map<string, BlockNode*> nodeMap;
    for (auto& kv : hardMap) {
        nodeMap[kv.first] = new BlockNode(
            kv.first,
            kv.second.width,
            kv.second.height
        );
    }

    // 2. 針對每個 SymGroup 建立 ASFSubtree
    vector<BlockNode*> islands;
    unordered_set<string> used;  // 記錄已用過的 block 名稱
    for (auto& G : symGroups) {
        // 2.1 收集這一組的代表元
        vector<BlockNode*> reps;
        // (a) 每對 SymPair，只取 name2（右側）當代表元
        for (auto& sp : G.symPairs) {
            BlockNode* right = nodeMap[sp.name2];
            reps.push_back(right);
            used.insert(sp.name1);
            used.insert(sp.name2);
        }
        // (b) 每個 SymSelf 就把自己放入 reps
        for (auto& ss : G.symSelfs) {
            BlockNode* self = nodeMap[ss.name];
            reps.push_back(self);
            used.insert(ss.name);
        }

        // 2.2 建立 ASFSubtree 並存 symPairs / symSelfs
        ASFSubtree* A = new ASFSubtree();
        A->symPairs = G.symPairs;   // 保留這組的 SymPair 資訊
        A->symSelfs = G.symSelfs;   // 保留這組的 SymSelf 資訊

        // 2.3 用 reps 建樹（代表元依序鏈接）
        A->buildASF(reps);
		
        // 2.4 先把對稱軸設成 0（packIsland 會自動更新）
        A->assignAxis(0);
        BlockNode* island = buildOptimizedIsland(A);
        islMap[island->name] = A;
        islands.push_back(island);
    }

    // 3. 取出所有非對稱元件
    vector<BlockNode*> others;
    for (auto& kv : nodeMap) {
        if (!used.count(kv.first)) {
            others.push_back(kv.second);
        }
    }
    // 4. 輸出所有 island 結構，以供後續 SA / Decompose 使用
    outIslands = islands;

    // 5. 回傳 slicing?tree 的根節點
    //    buildHB 會把 islands + others 結合成一棵初始的 Slicing Tree
    return buildHB(islands, others);
}


//------------------------------------------
// 產生 B*-Tree 輸入
//------------------------------------------
static void collectLeavesPre(HBNode* root, vector<BlockNode*>& out) {
    if (!root) return;
    out.push_back(root->blk);  // 直接收集 BlockNode*
    collectLeavesPre(root->left, out);
    collectLeavesPre(root->right, out);
}

static void collectLeavesIn(HBNode* root, vector<BlockNode*>& out) {
    if (!root) return;
    collectLeavesIn(root->left, out);
    out.push_back(root->blk);  // 直接收集 BlockNode*
    collectLeavesIn(root->right, out);
}

// 2) 轉成 一批 Node<int64_t>*，並同時填 pre/in
tuple<vector<Node<int64_t>*>, vector<Node<int64_t>*>> 
MakeBStarInput(HBNode* hbRoot) {
    // (A) 先收 preBlks / inBlks
    vector<BlockNode*> preBlks, inBlks;
    collectLeavesPre(hbRoot, preBlks);
    collectLeavesIn( hbRoot, inBlks );
    assert(preBlks.size() == inBlks.size());
    size_t N = preBlks.size();

    // (B) 只對每個 BlockNode new 一次 Node
    unordered_map<BlockNode*, Node<int64_t>*> mp;
    mp.reserve(N);
    for (auto* b : preBlks) {
        if (!mp.count(b)) {
            auto* n = new Node<int64_t>();
            n->width   = b->width;
            n->height  = b->height;
            n->name    = b->name;
            n->rotated = b->rotated;
            mp[b] = n;
        }
    }

    // (C) 同一支 Node 放到 pre/in，順序不同
    vector<Node<int64_t>*> pre(N), in(N);
    for (size_t i = 0; i < N; ++i) {
        pre[i] = mp[ preBlks[i] ];
        in [i] = mp[ inBlks[i] ];
    }

    return {pre, in};
}

// 深度複製整棵 HB*-Tree
HBNode* cloneTree(const HBNode* root) {
    if (!root) return nullptr;

    // 複製 BlockNode
    BlockNode* b = root->blk;
    BlockNode* blkCopy = new BlockNode(b->name, b->width, b->height);
    blkCopy->relX = b->relX;
    blkCopy->relY = b->relY;
    blkCopy->rotated = b->rotated;

    HBNode* node = new HBNode(blkCopy, root->isIsland);  // ? 保留 isIsland 標記

    // 遞迴複製子樹
    node->left  = cloneTree(root->left);
    node->right = cloneTree(root->right);

    return node;
}

// 遞迴釋放 HB*-Tree
void deleteTree(HBNode* root) {
    if (!root) return;

    deleteTree(root->left);
    deleteTree(root->right);

    delete root->blk;  // ? 無論是否是 Island，blk 都是 BlockNode*
    delete root;
}

//共同輔助函式//
 
// -----------------------------------------------------------------------------
// 1. 收集整棵樹所有節點
static void collectAllNodes(HBNode* n, vector<HBNode*>& out) {
    if (!n) return;
    out.push_back(n);
    collectAllNodes(n->left,  out);
    collectAllNodes(n->right, out);
}

// -----------------------------------------------------------------------------
// 2. 在樹中找 parent
static HBNode* findParent(HBNode* root, HBNode* target) {
    if (!root || root == target) return nullptr;
    if (root->left == target || root->right == target)
        return root;
    HBNode* p = findParent(root->left, target);
    if (p) return p;  // 如果在左子樹找到了父節點，則返回
    return findParent(root->right, target);  // 如果在右子樹找不到，則返回
}

// -----------------------------------------------------------------------------
// 3. detach target 子樹（不會刪掉），同時把 parent->child 清空
static HBNode* detachSubtree(HBNode* root, HBNode* target) {
    // 找到父節點
    HBNode* p = findParent(root, target);
    if (!p) return nullptr;

    // 如果父節點是 null，則無法進行 detach
    if (p->left == target) {
        p->left = nullptr;
    } else if (p->right == target) {
        p->right = nullptr;
    } else {
        return nullptr;  // 如果 target 不是父節點的子節點
    }

    return target;
}

// -----------------------------------------------------------------------------
// 4. attach subtree 到 parent（只在有空位時 attach，否則跳過）
static void attachSubtree(HBNode* parent, HBNode* subtree) {
    if (!parent || !subtree) return;

    // 優先附加到左子樹
    if (!parent->left) {
        parent->left = subtree;
    }
    // 如果左子樹已經存在，再附加到右子樹
    else if (!parent->right) {
        parent->right = subtree;
    }
    // 如果左右子樹都滿，則跳過
    else {
        return;
    }
}


// -----------------------------------------------------------------------------
// 擾動操作

// Op1: Rotate 一個普通模組（交換寬與高）
void perturbRotate(HBNode* root) {
    vector<HBNode*> nodes, mods;
    collectAllNodes(root, nodes);
    for (auto* n : nodes)
        if (!n->isIsland)
            mods.push_back(n);
    if (mods.empty()) return;
    HBNode* m = mods[rand() % mods.size()];
    swap(m->blk->width, m->blk->height);
    m->blk->rotated = !m->blk->rotated;
}

// Op2: Move 一個子樹到另一個 parent
void perturbMove(HBNode* root) {
    vector<HBNode*> nodes;
    collectAllNodes(root, nodes);
    if (nodes.size() < 2) return;

    // 隨機選 A（排除 root）
    HBNode* A = nullptr;
    while (!A || A == root) A = nodes[rand() % nodes.size()];

    // detach A
    HBNode* sub = detachSubtree(root, A);
    if (!sub) return;

    // 從剩下的樹選 parent B（包含 root）
    vector<HBNode*> parents;
    collectAllNodes(root, parents);
    if (parents.empty()) return;

    HBNode* B = nullptr;
    int tries = 0;
    // 找到有空位的 parent
    while (tries < (int)parents.size()) {
        B = parents[rand() % parents.size()];
        if (B != sub && (!B->left || !B->right)) break;
        ++tries;
    }
    if (!B || B == sub) return;

    // attach 到 B
    attachSubtree(B, sub);
}

// Op3: 隨機交換兩個 HBNode 在樹中的位置
void perturbSwapTwoNodesInTree(HBNode* root) {
    // 收集所有的節點
    vector<HBNode*> nodes;
    collectAllNodes(root, nodes);

    if (nodes.size() < 2) return;  // 如果節點數量少於兩個，就不需要做交換

    // 隨機選擇兩個不同的節點
    int a = rand() % nodes.size();
    int b = rand() % nodes.size();
    while (a == b) {
        b = rand() % nodes.size();  // 確保兩個節點不相同
    }

    HBNode* nodeA = nodes[a];
    HBNode* nodeB = nodes[b];

    // 找到它們的父節點
    HBNode* parentA = findParent(root, nodeA);
    HBNode* parentB = findParent(root, nodeB);

    if (!parentA || !parentB || nodeA == root || nodeB == root) return;  // 如果找不到父節點或交換 root，則退出

    // 記錄它們的子節點
    HBNode* leftA = nodeA->left;
    HBNode* rightA = nodeA->right;
    HBNode* leftB = nodeB->left;
    HBNode* rightB = nodeB->right;

    // 確保 A 和 B 互不為祖孫節點
    if (findParent(nodeA, nodeB) || findParent(nodeB, nodeA)) return;  // 防止祖孫節點交換

    // 更新父節點指標，交換位置
    if (parentA->left == nodeA) {
        parentA->left = nodeB;
    } else {
        parentA->right = nodeB;
    }

    if (parentB->left == nodeB) {
        parentB->left = nodeA;
    } else {
        parentB->right = nodeA;
    }

    // 更新節點的子節點指標
    nodeA->left = leftB;
    nodeA->right = rightB;
    nodeB->left = leftA;
    nodeB->right = rightA;
}
/**
 * ApplyRandomOp
 * 隨機從 Op1–Op5 選一種擾動，並套用到 HB*-Tree 上。
 * Op1–Op3 操作 HBNode 結構（旋轉、移動、交換），
 * Op4–Op5 操作 ASFSubtree（更換代表元／轉換對稱類型）:contentReference[oaicite:5]{index=5}。
 */
void ApplyRandomOp(HBNode* root, const vector<SymGroup>& symGroups) {
    int op = rand() % 3;
    switch (op) {
      case 0: perturbRotate(root);                   			break;  // Op1
      case 1: perturbMove(root);                     			break;  // Op2
      case 2: perturbSwapTwoNodesInTree(root);                     	break;  // Op3
    }
}
// 把 packAndGetArea 改成同時回傳 pre,in,names 與 area
struct PackResult {
  vector<Node<int64_t>*> pre, in;
  int64_t                area;
};
PackResult packOnce(
    HBNode*                            root
) {
    auto [pre,in] = MakeBStarInput(root);
    BStarTree<int64_t> bst;      // static → 避免每次重建物件
    bst.buildTree(pre, in);
    bst.setPosition();
    int64_t area = bst.getArea();
    return {pre,in,area};
}

void updateHardBlocks(
    const vector<Node<int64_t>*>&       pre,
    map<string, HardBlock>&        hardMap,
    const unordered_map<string, ASFSubtree*>& islMap
) {
    for (auto* node : pre) {
        const auto& id = node->name;

        // --- 1) Island 節點 ---
        if (id.rfind("ISL_", 0) == 0) {
            auto itA = islMap.find(id);
            if (itA == islMap.end()) continue;
            ASFSubtree* A = itA->second;

            double baseX = node->x;
            double baseY = node->y;
            double axis  = baseX + A->symmetryAxisCoord;

            // 1.1 放代表元（代表元的 relX/relY 寫在 BlockNode 裡）
            for (auto* rep : A->representatives) {
                auto itHB = hardMap.find(rep->name);
                if (itHB == hardMap.end()) continue;
                auto& hb = itHB->second;
                hb.x       = baseX + rep->relX;
                hb.y       = baseY + rep->relY;
                hb.width   = rep->width;
                hb.height  = rep->height;
                hb.rotated = rep->rotated;
            }

            // 1.2 放鏡射對：直接用 A->symPairs
            //    SymPair 裡 name2 為代表元、name1 為要放鏡射的那顆
            for (auto const& p : A->symPairs) {
                auto& repHb = hardMap.at(p.name2);
                auto& mirHb = hardMap.at(p.name1);
		if (repHb.width != mirHb.width || repHb.height != mirHb.height){			mirHb.rotated = !mirHb.rotated;
		}
                mirHb.x       = 2*axis - (repHb.x + repHb.width);
                mirHb.y       = repHb.y;
                mirHb.width   = repHb.width;
                mirHb.height  = repHb.height;
            }

            // 1.3 放自對稱：直接用 A->symSelfs
            for (auto const& s : A->symSelfs) {
                auto& hb = hardMap.at(s.name);
                // x 以對稱軸為中心
                hb.x = axis - hb.width/2.0;
                // y/width/height/rotated 已在代表元階段設定完畢
            }
        }
        // --- 2) 一般 HardBlock（非 Island）---
        else {
            auto itHB = hardMap.find(id);
            if (itHB == hardMap.end()) continue;
            auto& hb = itHB->second;
            hb.x       = node->x;
            hb.y       = node->y;
            hb.width   = node->width;
            hb.height  = node->height;
            hb.rotated = node->rotated;  // 或依需要改為 node->rotated
        }
    }
}



bool hasOverlap(const map<string,HardBlock>& blockMap) {
    // 將所有硬核模組收成 vector 方便兩兩比對
    struct Rect { int x1,y1,x2,y2; };
    vector<Rect> rects;
    rects.reserve(blockMap.size());
    for (auto& kv : blockMap) {
        const auto& hb = kv.second;
        Rect r{ hb.x, hb.y, hb.x + hb.width, hb.y + hb.height };
        rects.push_back(r);
    }
    int n = (int)rects.size();
    for (int i = 0; i < n; ++i) {
        for (int j = i+1; j < n; ++j) {
            int w = min(rects[i].x2, rects[j].x2)
                  - max(rects[i].x1, rects[j].x1);
            int h = min(rects[i].y2, rects[j].y2)
                  - max(rects[i].y1, rects[j].y1);
            if (w > 0 && h > 0) {
                return true;  // 有任何正面積交集，即重疊
            }
        }
    }
    return false;
}
/**
 * simulatedAnnealing
 * @param  initHB    初始 HB*-Tree
 * @param  hardMap   模組尺寸與放置資訊
 * @param  symGroups 對稱群組
 * @param  T0        初始溫度
 * @param  Tmin      終止溫度門檻
 * @param  alpha     降溫係數 (0<alpha<1)
 * @param  L         每個溫度層的擾動次數
 * @return tuple<最佳 HBNode*, 最佳面積>
 */
tuple<HBNode*,int64_t> simulatedAnnealing(
    HBNode* initHB,
    const map<string, HardBlock>& hardMap,
    const unordered_map<string, ASFSubtree*>& islMap,  // ? 新增這一行
    const vector<SymGroup>& symGroups,
    double T0 = 1000,
    double Tmin = 1e-3,
    double alpha = 0.95,
    int L = 5000
) {
    // 初始化 current / best
    HBNode* currHB   = cloneTree(initHB);
    auto R = packOnce(currHB);
	int64_t currArea = R.area;
    HBNode* bestHB   = cloneTree(currHB);
    int64_t bestArea = R.area;

    // 隨機引擎
    mt19937_64 rng(random_device{}());
    uniform_real_distribution<double> uni(0.0, 1.0);

    double T = T0;
    while (T > Tmin) {
        for (int iter = 0; iter < L; ++iter) {
            // 複製並擾動
            HBNode* candHB = cloneTree(currHB);
            ApplyRandomOp(candHB, symGroups);

            // 先 Pack 算面積
            auto R = packOnce(candHB);
			int64_t candArea = R.area;

            // 更新 blockMap 座標
            // localMap copy 自原始 hardMap，避免污染外層
            auto localMap = hardMap;

            updateHardBlocks(R.pre, localMap, islMap);
            

            // 硬性排除：只要有重疊就丟掉候選解
            if (hasOverlap(localMap)) {
                deleteTree(candHB);
                continue;
            }

            // Metropolis 準則
            int64_t delta = candArea - currArea;
            if (delta <= 0 || exp(-delta / T) > uni(rng)) {
                deleteTree(currHB);
                currHB   = candHB;
                currArea = candArea;
                // 更新全域最佳
                if (currArea < bestArea) {
                    deleteTree(bestHB);
                    bestHB   = cloneTree(currHB);
                    bestArea = currArea;
                }
            } else {
                deleteTree(candHB);
            }
        }

        // 降溫
        T *= alpha;
	}
        //cout << "SA 結束，bestArea=" << bestArea << endl;
    return {bestHB, bestArea};
}
//------------------------------------------
// 輸出 .out，並做 normalize
//------------------------------------------
void ExportOutput(
    const string&              filename,
    map<string,HardBlock>&     hardMap,
    int64_t                    area
){
    // normalize: 確保所有 x,y ?0
    int minX=INT_MAX, minY=INT_MAX;
    for(auto& kv: hardMap){
        minX = min(minX, kv.second.x);
        minY = min(minY, kv.second.y);
    }
    for(auto& kv: hardMap){
        kv.second.x -= minX;
        kv.second.y -= minY;
    }

    ofstream fout(filename);
    fout<<"Area "<<area<<"\n\n";
    fout<<"NumHardBlocks "<<hardMap.size()<<"\n\n";
    for(auto& kv: hardMap){
        auto& hb=kv.second;
        fout<<hb.name<<" "
            <<hb.x<<" "<<hb.y<<" "
            <<(hb.rotated?1:0)<<"\n";
    }
    cout<<"Output written to "<<filename<<"\n";
}

//------------------------------------------
// main()
//------------------------------------------
int main(int argc, char* argv[]){
    if(argc<3){
        cerr<<"Usage: "<<argv[0]<<" <input.txt> <output.out>\n";
        return 1;
    }

    // 1) 解析
    map<string,HardBlock> hardMap;
    vector<SymGroup>      symGroups;
    ParseInput(argv[1], hardMap, symGroups);
	unordered_map<string, ASFSubtree*> islMap;
    // 2) 初始放置 → HB*-Tree
    vector<BlockNode*> islands;
    HBNode* hbRoot = InitialPlacement(
        hardMap, symGroups, islands, islMap
    );
    // 執行 SA
	auto [optHB, optArea] = simulatedAnnealing(
	    hbRoot, hardMap, islMap, symGroups,
	    /*T0=*/1000000, /*Tmin=*/1e-3, /*alpha=*/0.9, /*L=*/1000 
	);
    
    // 3) 產生 B*-Tree 輸入
    auto [pre, in] = MakeBStarInput(optHB);

    // 4) 最終 pack
    BStarTree<int64_t> bst;
	bst.buildTree(pre, in);
	bst.setPosition();
	int64_t area = bst.getArea();
	cout << "\nComputed area = " << area << endl;

    // 5) 分解回對稱元件與非對稱元件
	updateHardBlocks(pre, hardMap, islMap);

    // 6) 輸出
    ExportOutput(argv[2], hardMap, area);
    return 0;
}

