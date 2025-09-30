#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <limits>
#include <numeric>
#include <chrono> 
using namespace std;

//---------------------------------------------
// 資料結構宣告
//---------------------------------------------

// 讀完 input 時暫存用
struct CellInput {
    string name;
    int width, height;    // 實際寬度、高度 (physical units)
    double xPrime, yPrime; // global placement 中的 (x, y)
};

// 和 input 直接讀入的 Blockage
struct BlockageInput {
    string name;
    int width, height;    // 實際佔據寬、高 (physical units)
    double x, y;          // 左下角座標
};

// 原始一整條 Row (完全沒有拆 subrow)
struct RowInput {
    string name;
    int siteWidth, rowHeight; // siteWidth: 每格寬度；rowHeight: 一條 row 的高度 (physical units)
    double x, y;              // 左下角座標
    int numSites;             // 這條 row 的 site 總格數
};

// 將一條 Row 切割後，裡面一段 「連續 free site」就形成一個 SubRow
struct SubRow {
    int rowId;            // 對應到哪個 RowInput index
    double xStart, y;     // SubRow 左下角實際座標 (physical units)
    int siteWidth;        // 這段 SubRow 的 site 寬度 (原 row 的 siteWidth)
    int numSites;         // 這段 SubRow 內連續 free site 的總數
    int usedSites=0;

    // 目前被分配到這個 SubRow 的所有 Cell (pointer)
    // 每次放新 cell 時都要 update sr.cells，並呼叫 PlaceSubRow 重新算位置
    vector<struct Cell*> cells;
};

// 最終在每個 SubRow 裡面做 clustering + dynamic programming 時會用到
struct Cluster {
    int nFirst, nLast; // 代表這個 cluster 包含 subrow.cells 中 index [nFirst, nLast] 的 cell
    int wSum;          // 這個 cluster 總共佔了多少格 site (= Σ w[i])
    int eSum;          // 權重總和 (這裡都用 1)
    int qSum;          // Σ e[i] * (xPrimeIdx[i] - widthBefore[i])，用以求最優 xCluster
    double xCluster;   // cluster 在 site index 上的最適放置位置 (real number)
};

// 真正在合法化過程中使用的 Cell struct
struct Cell {
    string name;
    int width, height;   // 實際寬度、高度 (physical units)
    double xPrime, yPrime; // global placement 中的 (x, y)

    // 以下字段在合法化過程中會更新
    double xFinal, yFinal; // 最後的合法座標
};

//---------------------------------------------
// 全域變數
//---------------------------------------------

int MaxDispConstraint = 0;               // 讀自 input
vector<Cell>        allCells;            // 由 cellMap 轉換而來
vector<BlockageInput> allBlocks;         // 由 blockages 轉換而來
vector<RowInput>    origRows;            // 由 rows 轉換而來
vector<SubRow>      subRows;             // BuildSubRows 後得到的 subRows

//---------------------------------------------
// 函式宣告
//---------------------------------------------

void ParseInput(const string& filename,
                map<string, CellInput>& cellMapInput,
                vector<BlockageInput>& blockagesInput,
                vector<RowInput>& rowsInput);

void BuildSubRows(const vector<BlockageInput>& blockagesInput,
                  const vector<RowInput>& rowsInput,
                  vector<SubRow>& subRows);

void AbacusLegalize(vector<Cell>& allCells, vector<SubRow>& subRows);

bool PlaceSubRow(SubRow &sr);

void CollapseCluster(vector<Cluster>& clusters, int idx, int subrowNumSites);
void ExportOutput(const string& filename, double totalDist, double maxDist, vector<Cell>& allCells);

//---------------------------------------------
// ParseInput: 讀入 file 並把資料放進 cellMapInput, blockagesInput, rowsInput
//---------------------------------------------
void ParseInput(const string& filename,
                map<string, CellInput>& cellMapInput,
                vector<BlockageInput>& blockagesInput,
                vector<RowInput>& rowsInput) {
    ifstream fin(filename);
    if (!fin) {
        cerr << "無法開啟 " << filename << endl;
        exit(1);
    }

    string line, kw;
    while (getline(fin, line)) {
        if (line.empty() || line[0] == '/') continue;
        istringstream iss(line);
        iss >> kw;
        if (!iss) continue;

        // 讀 MaxDisplacementConstraint
        if (kw == "MaxDisplacementConstraint") {
            iss >> MaxDispConstraint;
        }
        // 讀 NumCells，接著 N 行 Cell
        else if (kw == "NumCells") {
            int N; iss >> N;
            for (int i = 0; i < N; i++) {
                string subline;
                getline(fin, subline);
                if (subline.empty() || subline[0] == '/') {
                    i--; continue;
                }
                istringstream ss(subline);
                string dummy, name; 
                int w, h; double x, y;
                ss >> dummy >> name >> w >> h >> x >> y;
                CellInput ci;
                ci.name    = name;
                ci.width   = w;
                ci.height  = h;
                ci.xPrime  = x;
                ci.yPrime  = y;
                cellMapInput[name] = ci;
            }
        }
        // 讀 NumBlockages，接著 M 行 Blockage
        else if (kw == "NumBlockages") {
            int M; iss >> M;
            for (int i = 0; i < M; i++) {
                string subline;
                getline(fin, subline);
                if (subline.empty() || subline[0] == '/') {
                    i--; continue;
                }
                istringstream ss(subline);
                string dummy, name; 
                int w, h, x, y;
                ss >> dummy >> name >> w >> h >> x >> y;
                BlockageInput bi;
                bi.name   = name;
                bi.width  = w;
                bi.height = h;
                bi.x      = x;
                bi.y      = y;
                blockagesInput.push_back(bi);
            }
        }
        // 讀 NumRows，接著 R 行 Row
        else if (kw == "NumRows") {
            int R; iss >> R;
            for (int i = 0; i < R; i++) {
                string subline;
                getline(fin, subline);
                if (subline.empty() || subline[0] == '/') {
                    i--; continue;
                }
                istringstream ss(subline);
                string dummy, name;
                int sw, rh, sn; 
                int x, y;
                ss >> dummy >> name >> sw >> rh >> x >> y >> sn;
                RowInput ri;
                ri.name      = name;
                ri.siteWidth = sw;
                ri.rowHeight = rh;
                ri.x         = x;
                ri.y         = y;
                ri.numSites  = sn;
                rowsInput.push_back(ri);
            }
        }
        else {
            // 其他關鍵字略過
            continue;
        }
    }
}

//---------------------------------------------
// BuildSubRows: 依據 origRows 與 blockagesInput，將每條 Row 切割成多個 SubRow
//---------------------------------------------
void BuildSubRows(const vector<BlockageInput>& blockagesInput,
                  const vector<RowInput>& rowsInput,
                  vector<SubRow>& subRows)
{
    subRows.clear();

    cout << "===== DEBUG: 開始產生 SubRow =====" << endl;
    
    // 對每一條原始 RowInput 來做
    for (int rid = 0; rid < (int)rowsInput.size(); rid++) {
        const RowInput &row = rowsInput[rid];
        int numSites = row.numSites;
        int sw = row.siteWidth;
/* 
        cout << endl;
        cout << "Row " << rid << " (name=\"" << row.name << "\")：" << endl;
        cout << "  x=" << row.x << "  y=" << row.y
             << "  siteWidth=" << sw << "  numSites=" << numSites << endl;
*/ 
        // 建立一個 boolean array，記錄這條 row 哪些 site index 被 blockage 占用
        vector<bool> occupied(numSites, false);

        // 掃一遍所有 blockages，若該 blockage.y == row.y 且高度一樣，就標記被占位
        for (auto &blk : blockagesInput) {
            // 如果 Blockage 的 y 範圍完全在 Row 的 y 範圍內 blk.y >= row.y && (blk.y + blk.height) <= (row.y + row.rowHeight)
            if (!((blk.y+blk.height <= row.y)||(blk.y >= row.y+row.rowHeight))) {
                // 計算 Blockage 占據的起始 site index
                int startIdx = int(floor((double(blk.x) - double(row.x)) / double(sw)));
		int endIdx = int(floor((double(blk.x) + double(blk.width) - double(row.x)) / double(sw)));
                // 計算 Blockage 佔據的 site 數（向上取整）
                int needed = endIdx-startIdx+1;
		//int needed = (blk.width + sw - 1) / sw;
/* 
                cout << "  Blockage 在 y=" << blk.y
                     << "，width=" << blk.width << "，從 x=" << blk.x
                     << " 佔 " << needed << " 個 site，startIdx=" << startIdx << endl;
*/ 
                // 標記占據的 site
                for (int k = 0; k < needed && startIdx + k < numSites; k++) {
                    if (startIdx + k >= 0 && startIdx + k < numSites) {
                        occupied[startIdx + k] = true;
                    }
                }
            }
        }

        // 印出 occupied 陣列
        //cout << "  Occupied site indices: ";
        bool firstPrint = true;
        for (int i = 0; i < numSites; i++) {
            if (occupied[i]) {
                //if (!firstPrint) cout << ", ";
                //cout << i;
                firstPrint = false;
            }
        }
        if (firstPrint) {
            cout << "";//"（無任何 site 被占）";
        }
        //cout << endl;

        // 接下來從 occupied array 中，掃出所有連續 false 的區段 → 每段形成一個 SubRow
        int cursor = 0;
        while (cursor < numSites) {
            // 跳過被占的 site
            if (occupied[cursor]) { 
                cursor++; 
                continue; 
            }

            // 找到一段 free interval 的開頭
            int startFree = cursor;
            while (cursor < numSites && !occupied[cursor]) {
                cursor++;
            }
            int endFree = cursor - 1;  // inclusive

            // 這段 [startFree, endFree] 都是 free site
            SubRow sr;
            sr.rowId     = rid;
            sr.siteWidth = sw;
            sr.y         = row.y;
            sr.xStart    = row.x + startFree * sw;
            sr.numSites  = endFree - startFree + 1;
            // sr.cells 一開始空

/*            // 印出這段 SubRow 的資訊
            cout << "  生成 SubRow -> startFree=" << startFree
                 << ", endFree=" << endFree
                 << ", xStart=" << sr.xStart
                 << ", y=" << sr.y
                 << ", numSites=" << sr.numSites << endl;
*/
            subRows.push_back(sr);
        }
    }

    cout << "===== DEBUG: SubRow 產生完畢，總共 " << subRows.size() << " 個 SubRow =====" << endl;
}


void AbacusLegalize(vector<Cell>& allCells, vector<SubRow>& subRows) {
    int Ncells = allCells.size();
    int Nsub   = subRows.size();

    // === 1. 建立 multimap: subRow.y → index ===
    multimap<double, int> y_to_subrows;
    for (int i = 0; i < Nsub; ++i)
        y_to_subrows.emplace(subRows[i].y, i);

    const int yRange = 145;       // 上下最多找幾條 SubRow
    const int trialLimit = 20;   // 最多試幾次

    for (int i = 0; i < Ncells; i++) {
        Cell &ci = allCells[i];

        double bestCost       = numeric_limits<double>::infinity();
        int    bestSubRowIdx  = -1;

        // === 2. 找與 ci.yPrime 最接近的 subrow ===
        vector<int> candidateSubRows;

        auto it = y_to_subrows.lower_bound(ci.yPrime);

        // 向下擴展 yRange 條
        auto down = it;
        for (int j = 0; j < yRange && down != y_to_subrows.begin(); ++j) {
            --down;
            candidateSubRows.push_back(down->second);
        }

        // 向上擴展 yRange 條（包含 it 自己）
        auto up = it;
        for (int j = 0; j < yRange && up != y_to_subrows.end(); ++j, ++up) {
            candidateSubRows.push_back(up->second);
        }
	sort(candidateSubRows.begin(), candidateSubRows.end(),
    	     [&](int a, int b) {
         	 return abs(subRows[a].y - ci.yPrime) < abs(subRows[b].y - ci.yPrime);
    	     });

        int trialCount = 0;

        for (int sidx : candidateSubRows) {
            SubRow &origSr = subRows[sidx];
            int sw         = origSr.siteWidth;

            int neededSites = (ci.width + sw - 1) / sw;
            int freeSites = origSr.numSites - origSr.usedSites;
            if (neededSites > freeSites)
                continue;

            origSr.cells.push_back(&ci);
            origSr.usedSites += neededSites;

            bool overMaxDisp = PlaceSubRow(origSr);

            if (!overMaxDisp) {
                double x_new = ci.xFinal;
                double y_new = origSr.y;
                double dx    = x_new - ci.xPrime;
                double dy    = y_new - ci.yPrime;
                double costCi= sqrt(dx*dx + dy*dy);

                if (costCi < bestCost) {
                    bestCost      = costCi;
                    bestSubRowIdx = sidx;
                    trialCount++;
                    if (bestCost < 1.5 || trialCount >= trialLimit)
                        break;
                }
            }

            origSr.cells.pop_back();
            origSr.usedSites -= neededSites;
        }

        if (bestSubRowIdx >= 0) {
            SubRow &bestSr = subRows[bestSubRowIdx];
            bestSr.cells.push_back(&ci);
            bestSr.usedSites += (ci.width + bestSr.siteWidth - 1) / bestSr.siteWidth;
            PlaceSubRow(bestSr);
        } else {
            cerr << "Error: Cell " << ci.name << " 無法合法化到任何 subrow (MaxDisp too small?)" << endl;
            exit(1);
        }
    }
}
//---------------------------------------------
// PlaceSubRow: 針對一個 subRow 做 cluster + dynamic programming，
//              更新 subRow 裡每個 cell 的 xFinal, yFinal
// 回傳 Σ (idx - xPrimeIdx)^2 作為 x 方向 cost sum (不含 y 差)，
//
// 每個 cell w[i] = ceil(cell.width / siteWidth)，
// xPrimeIdx[i] = round( (xPrime - xStart) / siteWidth )，並 clamp。
//---------------------------------------------
bool PlaceSubRow(SubRow &sr) {
    int N = sr.cells.size();
    if (N == 0) return false;

    // 1) 先把這個 subrow 內的 cells 排序：依照它們的 global xPrime
    //sort(sr.cells.begin(), sr.cells.end(), [](Cell* a, Cell* b){
        //return a->xPrime < b->xPrime;
    //});
            // 3) 把這條子列裡的每個 Cell 目前的 (xFinal, yFinal) 都 snapshot 下來

    vector<pair<double,double>> backup(N);
    // 2) 計算 w[i], xPrimeIdx[i], e[i] (全部設為 1)
    vector<int> xPrimeIdx(N), w(N), e(N, 1);
    for (int i = 0; i < N; i++) {
        Cell *c  = sr.cells[i];
        backup[i] = { c->xFinal, c->yFinal };
        int sw   = sr.siteWidth;
        // 向上取整計算要佔用多少 site
        w[i]     = (c->width + sw - 1) / sw;

        // global xPrime 先轉成理想的 site index
        double raw = (c->xPrime - sr.xStart) / sw;
        int idx   = int(round(raw));
        // clamp 到合法的 [0, numSites - w[i]]
        idx       = max(0, min(idx, sr.numSites - w[i]));
        xPrimeIdx[i] = idx;
    }

    // 3) 執行 cluster + merge 的 dynamic programming
    vector<Cluster> clusters;
    clusters.reserve(N);

    // i=0...N-1
    for (int i = 0; i < N; i++) {
        if (i == 0) {
            // 第一顆 cell 直接新建 cluster
            Cluster c;
            c.nFirst   = 0;
            c.nLast    = 0;
            c.wSum     = w[0];
            c.eSum     = e[0];
            c.qSum     = e[0] * (xPrimeIdx[0] - 0);
            // 直接把 c.xCluster 設為整數 xPrimeIdx[0]
            c.xCluster = xPrimeIdx[0];
            clusters.push_back(c);
        }
        else {
            Cluster &lastC = clusters.back();
            if (lastC.xCluster + lastC.wSum <= xPrimeIdx[i]) {
                // 單獨新建一個 cluster
                Cluster c;
                c.nFirst   = i;
                c.nLast    = i;
                c.wSum     = w[i];
                c.eSum     = e[i];
                c.qSum     = e[i] * (xPrimeIdx[i] - 0);
                c.xCluster = xPrimeIdx[i];
                clusters.push_back(c);
            }
            else {
                // 要合併到 lastC
                int oldWSum = lastC.wSum;
                int oldESum = lastC.eSum;
                int oldQSum = lastC.qSum;

                lastC.nLast = i;
                lastC.wSum  = oldWSum + w[i];
                lastC.eSum  = oldESum + e[i];
                lastC.qSum  = oldQSum + e[i]*(xPrimeIdx[i] - oldWSum);

                // CollapseCluster 內做唯一一次「四捨五入 & clamp」
                CollapseCluster(clusters, int(clusters.size()) - 1, sr.numSites);
            }
        }
    }

    // 4) clusters collapse 完，就可以把每顆 cell 的最終 idx 算出來
    vector<int> idx(N);
    for (auto &c : clusters) {
        double base = c.xCluster;
        for (int j = c.nFirst; j <= c.nLast; j++) {
            int ix = int(base + 0.5);   // 四捨五入
            idx[j] = ix;
            base += w[j];
        }
    }

    // 5) 最後把 idx 轉成真實 xFinal, yFinal，並計算 x 差平方和
    for (int i = 0; i < N; i++) {
        Cell *c = sr.cells[i];
        double newX = sr.xStart + idx[i] * sr.siteWidth;

        // 同步更新 cell 的最終座標 (先只管 x, y 依 subrow.y)
        c->xFinal = newX;
        c->yFinal = sr.y;
        double dx = c->xFinal - c->xPrime;
        double dy = c->yFinal - c->yPrime;
        double cost = sqrt(dx*dx + dy*dy);
        if (cost > MaxDispConstraint){
        	// restore 每個 cell
            for (int k = 0; k < N; k++) {
                Cell *cptr = sr.cells[k];
                cptr->xFinal = backup[k].first;
                cptr->yFinal = backup[k].second;
            }
			return true;
		} 
    }
    return false;
}

//---------------------------------------------
// CollapseCluster: 當新加入 cell 使 cluster 可能 overlap，
// 需要重新計算 cluster.xCluster 並與前一個 cluster 比較是否要合併
//---------------------------------------------
void CollapseCluster(vector<Cluster>& clusters, int idx, int subrowNumSites) {
    Cluster &c = clusters[idx];

    // 1) 計算這個 cluster 的最適放置位置 xCluster
    c.xCluster = double(c.qSum) / double(c.eSum);
    // clamp
    c.xCluster = max(0.0, c.xCluster);
    c.xCluster = min(c.xCluster, double(subrowNumSites - c.wSum));

    // 2) 檢查是否與前一個 cluster 重疊
    if (idx - 1 >= 0) {
        Cluster &prev = clusters[idx - 1];
        if (prev.xCluster + prev.wSum > c.xCluster) {
            // 如果重疊，就把 c 合併到 prev
            int oldWSum = prev.wSum;
            int oldESum = prev.eSum;
            int oldQSum = prev.qSum;

            prev.nLast = c.nLast;
            prev.wSum  = oldWSum + c.wSum;
            prev.eSum  = oldESum + c.eSum;
            prev.qSum  = oldQSum + c.qSum - c.eSum * oldWSum;

            // 刪除 c（vector.back()）
            clusters.pop_back();
            // 重新 collapse prev
            CollapseCluster(clusters, idx - 1, subrowNumSites);
        }
    }
}
//------------------------------------------
// 輸出 .out，並做 normalize
//------------------------------------------
void ExportOutput(
    const string&              	filename,
    double     					totalDist,
    double     					maxDist,
    vector<Cell>&        		allCells
){

    ofstream fout(filename);
    fout << "TotalDisplacement " << (int)ceil(totalDist) << "\n";
    fout << "MaxDisplacement " << (int)ceil(maxDist) << "\n";
    fout << "NumCells " << allCells.size() << "\n";
    for (auto &c : allCells) {
        // 最終 xFinal, yFinal 以整數印出(如果需要浮點可自行 format)
        double dx = c.xFinal - c.xPrime;
        double dy = c.yFinal - c.yPrime;
        double d  = sqrt(dx*dx + dy*dy);
        fout << c.name << " " 
             << c.xFinal << " " << c.yFinal;
        if (d > MaxDispConstraint){
        	fout << " " << int(ceil(d));
		}
		fout << endl;
    }
    
    cout<<"Output written to "<<filename<<"\n";


}

//---------------------------------------------
// main
//---------------------------------------------
int main(int argc, char* argv[]){
    if(argc<3){
        cerr<<"Usage: "<<argv[0]<<" <input.txt> <output.out>\n";
        return 1;
    }
    using namespace std::chrono;

    // 記錄開始時間
    auto start_time = high_resolution_clock::now();
	// -------------------------------------------------
    // 1. 先讀入原始 input：Cell, Blockage, Row
    // -------------------------------------------------
    map<string, CellInput> cellMapInput;
    vector<BlockageInput>  blockagesInput;
    vector<RowInput>       rowsInput;

    string inputfile = argv[1];
	string outputfile = argv[2]; 
    ParseInput(inputfile, cellMapInput, blockagesInput, rowsInput);
	cout << "MaxDispConstraint:" << MaxDispConstraint << endl;
    // -------------------------------------------------
    // 2. 把 cellMapInput 轉成 allCells vector，方便後續索引
    // -------------------------------------------------
    allCells.clear();
    allCells.reserve(cellMapInput.size());
    for (auto &kv : cellMapInput) {
        CellInput &ci = kv.second;
        Cell c;
        c.name    = ci.name;
        c.width   = ci.width;
        c.height  = ci.height;
        c.xPrime  = ci.xPrime;
        c.yPrime  = ci.yPrime;
        c.xFinal  = ci.xPrime; // 初值設成 global xPrime
        c.yFinal  = ci.yPrime;
        allCells.push_back(c);
    }

    // -------------------------------------------------
    // 3. 把 blockagesInput 和 rowsInput 也 copy 到全域 vector
    // -------------------------------------------------
    allBlocks  = blockagesInput;
    origRows   = rowsInput;

    // -------------------------------------------------
    // 4. 將每條 row 依 blockage 分割成 subRows
    // -------------------------------------------------
    BuildSubRows(allBlocks, origRows, subRows);

    // -------------------------------------------------
    // 5. Abacus Legalization
    //    先把 allCells 按 xPrime 從小到大排序，依序 legalize
    // -------------------------------------------------
    sort(allCells.begin(), allCells.end(),
         [](const Cell &a, const Cell &b){
             return a.xPrime < b.xPrime;
         });
    AbacusLegalize(allCells, subRows);

    // -------------------------------------------------
    // 6. 計算 total / max displacement
    // -------------------------------------------------
    double totalDist = 0.0;
    double maxDist   = 0.0;
    for (auto &c : allCells) {
        double dx = c.xFinal - c.xPrime;
        double dy = c.yFinal - c.yPrime;
        double d  = sqrt(dx*dx + dy*dy);
        totalDist += d;
        maxDist    = max(maxDist, d);
    }
	ExportOutput(outputfile, totalDist, maxDist, allCells);
    // 輸出結果：先印總移動、最大移動（取 ceil），然後每顆 cell 最終 x, y
    cout << "TotalDisplacement " << (int)ceil(totalDist) << endl;
    cout << "MaxDisplacement " << (int)ceil(maxDist) << endl;
    /*
    cout << "NumCells " << allCells.size() << endl;
    for (auto &c : allCells) {
        // 最終 xFinal, yFinal 以整數印出(如果需要浮點可自行 format)
        cout << c.name << " " 
             << c.xFinal << " " << c.yFinal << endl;
    }
	*/
    // =========================
    // 結束後計時
    auto end_time = high_resolution_clock::now();
    auto duration = duration_cast<milliseconds>(end_time - start_time);
    cout << "Runtime: " << duration.count() / 1000.0 << " seconds" << endl;
    return 0;
}

