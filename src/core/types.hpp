#pragma once
namespace einstein {
inline constexpr int kSize=5;          //棋盘大小
inline constexpr int kLayoutCount=720; //初始布局
inline constexpr int kRed=0;
inline constexpr int kBlue=1;
enum class Color {Red,Blue,None};//枚举颜色

struct Pos {
    int x;   // 列号（0基）：0=最左，4=最右
    int y;   // 行号（0基）：0=最上，4=最下
};
struct Move {
    int x0,y0;
    int x1,y1;
};

// 初始出发格
inline constexpr Pos preRegion[2][6] = {
    { {0,0}, {1,0}, {2,0}, {0,1}, {1,1}, {0,2} },   // 红方：左上三角
    { {4,4}, {3,4}, {2,4}, {4,3}, {3,3}, {4,2} },   // 蓝方：右下三角
};

// 前进方向 (Δx=列方向, Δy=行方向)
inline constexpr Pos Dir[2][3]= {
    { {1,0}, {0,1}, {1,1} },     // 红方：右、下、右下
    { {-1,0}, {0,-1}, {-1,-1} }, // 蓝方：左、上、左上
};

inline constexpr Pos Goal[2]= {
     {4,4}, {0,0}                // 红到右下角，蓝到左上角
};

inline int toInner(int c) { return c - 1; }
inline int toOuter(int c) { return c + 1; }

inline Color colorOf(int piece) {
    if(piece<0) return Color::Blue;
    if(piece>0) return Color::Red;
    return Color::None;
}
inline int numberOf(int piece) {
    if(piece<0) return -piece;
    return piece;
}

inline bool inBoard(int x,int y) {
    return x>=0&&x<kSize&&y>=0&&y<kSize;
}

//判断layout是否合法
inline bool isValidLayout(const int layout[6]) {
    bool seen[7]={};
    for(int i=0;i<6;++i) {
        int v=layout[i];
        if(v<1||v>6) return false;//越界
        if(seen[v]) return false;//重复
        seen[v]=true;
    }
    return true;
}

// ---- 布局编解码：0..719 <-> 1..6 的排列 ----
// 阶乘进制：FACT = {120,24,6,2,1,1}
inline void decode_layout(int code,int layout[6]) {
    const int FACT[6]={120,24,6,2,1,1};
    int pool[6]={1,2,3,4,5,6};
    int n=6;
    if(code<0) code=0;
    if(code>=kLayoutCount) code=kLayoutCount-1;
    for(int i=0;i<6;i++) {
        int idx=code/FACT[i];
        code%=FACT[i];
        layout[i]=pool[idx];
        for(int k=idx;k+1<n;k++) pool[k]=pool[k+1];
        n--;
    }
}
inline int encode_layout(const int layout[6]) {
    const int FACT[6]={120,24,6,2,1,1};
    int pool[6]={1,2,3,4,5,6};
    int n=6, code=0;
    if(!isValidLayout(layout)) return -1;
    for(int i=0;i<6;i++) {
        int idx=-1;
        for(int k=0;k<n;k++) if(pool[k]==layout[i]) { idx=k; break; }
        if(idx<0) return -1;
        code+=idx*FACT[i];
        for(int k=idx;k+1<n;k++) pool[k]=pool[k+1];
        n--;
    }
    return code;
}
}