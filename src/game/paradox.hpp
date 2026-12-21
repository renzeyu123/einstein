#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace einstein::paradox {
enum class Phase { Tarot, Reveal, Play, Reply, Won, Lost, Clear, Shop, Failed, Complete };
enum class Action { Open, Claim, Roll, Play, Reply, Next, Buy, Refresh, Sell, Reroll, TarotPack, Flip, BuyPiece, ChooseRoute, RewindBattle };
enum class Route { Normal, Elite, Event, Rest };
enum class Encounter { Cache, Reactor, Workshop };
struct RoutePlan {
    Route route=Route::Normal;
    Encounter encounter=Encounter::Cache;
    int destination=0, target=0, steps=0, gold=0;
    double factor=1;
    bool allowed=false;
};
enum class Kind { Law, Material, Pattern, Renumber, Swap, Clone, Enhance, Bias, Recruit };
enum Law { Motion, Potential, Mass, Speed, Gravity, Fission, Universe, Odd, Even,
           Prime, Mirror, Predator, Survivor, Perfect, Relativity, Hole, Singularity,
           Antimatter, Zero, Time, Constant, Entropy, Expansion, Evolution, Symmetry, Rewind, Perpetual,
           Reserve, Probability, KineticReset, Resonance, Conservation,
           Capacitor, Discharge, Afterglow, Implosion, Adjacent, Harmonics,
           ReserveFund, GoldStandard, Attrition, LastStand, BorrowedTime, FixedFate, BloodPact, Truce, Leverage, Countdown, Bulwark, SpellPower, SoulLink, BonePact, Relay, Laws };
int pathOf(int law);
enum Role { Regular, Deserter, Traitor, Vanguard, Hunter, Gunner, Cavalry, Guardian, Mage, Necromancer, Skeleton, Switcher, Roles };
enum Material { Plain, Gold, Glass, Steel, Flame, Crystal, Materials };
enum Pattern { Straight, Diagonal, Repeat, Series, Fibonacci, Alternating, Ritual, Exchange, Patterns };
enum class Stock { Sold, Piece, Magician, Empress, Wheel, Lovers, Justice, Moon, Star, Sun, Emperor };
struct Item {
    Stock type=Stock::Sold;
    int material=Plain;
    int role=Regular;
    bool tarot() const { return type>=Stock::Magician; }
};
struct Prize { Kind kind{}; int id=0; };
struct Move {
    // from 始终是骰子选中的行动者。远程换位另记第一枚己子，to 为第二枚。
    int from=-1,to=-1,partner=-1;
    int origin() const { return partner<0?from:partner; }
    int encode() const { return ((partner+1)*49+from)*49+to; }
};
struct ScoreValue {
    int base=0;
    double mult=1,factor=1,chain=1;
    int total=0;
    void calculate();
};
struct Points : ScoreValue {
    struct Beat { int slot=-1; ScoreValue value{}; };
    std::array<Beat,6> beats{}; // 首拍包含棋子和规律，随后只记录真正触发的卡
    int count=0;
    bool win=false;
    int fee=0;
    std::array<bool,5> fired{};
};
struct Run {
    static constexpr int targets[]={650,1000,1500,2400,3200,3800,5200,6800,9500,10500,11800,14000,17000,19000,24000};
    static constexpr int originalTargets[]={800,1350,2400,3800,5200,6300,8800,12000,20000,20500,22200,28500,28500,32000,39500};
    int target() const;
    static constexpr int stages=sizeof(targets)/sizeof(*targets);
    static constexpr int boardSide(int node) { return node<6?5+node/3:7; }
    static constexpr int baseSteps(int node) { return 15+2*(boardSide(node)-5); }
    static constexpr int eliteReward=7;
    struct Rival {
        std::array<int,5> laws{{-1,-1,-1,-1,-1}};
        int enhanced=0;
        int style=0,score=0,streak=0,previous=0,sacrifices=0;
        Points last{};
    } rival;
    Rival opponent(int node) const;
    bool canRewind() const {
        return (phase==Phase::Play || phase==Phase::Lost ||
            phase==Phase::Won || phase==Phase::Failed);
    }
    bool duel() const { return active.route==Route::Elite && active.target==0; }
    static double chainFor(int wins);
    std::array<Route,stages> trail{};
    RoutePlan plan(Route route) const;
    RoutePlan active{};
    int eliteBonus() const { return duel()?eliteReward:active.route==Route::Elite?5:0; }
    int stage=0, steps=baseSteps(0), score=0, coins=0, streak=0, round=1, turns=0;
    static constexpr int baseRerolls=2;
    int die=0, aiDie=0, rerolls=baseRerolls, income=0, refreshes=0;
    int flips=2,bonusSteps=0;
    int stepIncome=0,interestIncome=0,pactCost=0;
    bool shopReward=false;
    std::array<Item,2> shelf{};
    Phase phase=Phase::Play;
    std::array<int,49> board{};
    std::array<int,5> laws{{-1,-1,-1,-1,-1}};
    // 棋盘仍保存棋子身份，盾牌数字可重复。蓝方保持原编号。
    std::array<int,9> numbers{{0,1,2,3,4,5,6,7,8}};
    std::array<bool,5> upgraded{};
    int favored=0;
    int number(int piece) const { return piece>0?numbers[piece]:piece; }
    bool canClaim(int arg) const;
    bool canEnhance(int slot) const;
    std::array<int,9> materials{},roles{},blueRoles{};
    int roleOf(int piece) const { return piece<0?blueRoles[-piece]:roles[piece]; }
    int blueChance() const { return stage==0?0:5*(1+stage/3); }
    std::array<bool,Patterns> patterns{};
    std::array<int,3> offers{};
    Prize prize{};
    Points last{};
    Move reply{},played{}; // 实际落点可不同于请求的落点
    struct Effect {
        bool shield=false,spell=false,swap=false;
        int revive=0,exit=-1;
        int landing(int entry) const { return exit<0?entry:exit; }
        bool stayed() const { return shield || spell; }
    } ability;
    Effect effect(Move m) const;
    bool spent(int piece) const { return used_[8+piece]; }
    static constexpr int charge=5,rebirth=6;
    int cooldown(int piece) const;
    int aim=-1;
    bool portals() const { return !oldBoard_ && (stage==9 || stage==13); }
    bool shifting() const { return !oldBoard_ && stage==10; }
    bool crumbling() const { return !oldBoard_ && (stage==12 || stage==13); }
    bool laplace() const { return !oldBoard_ && stage==14; }
    static constexpr int driftChance=40;
    int portal(int cell) const;
    int arrival(Move m) const { return effect(m).landing(m.to); }
    bool demon(int piece) const;
    int demons() const { return int(demon(-1))+int(demon(-8)); }
    int swapAxis() const; // 下次交换的方向，1 为行、2 为列
    int swapIn() const;
    int swapped=0;
    int collapseIn() const;
    int fall=-1;
    explicit Run(std::uint32_t seed=1);
    int size() const { return boardSide(stage); }
    int pieces() const { return size()+1; }
    struct Field {
        std::array<bool,49> locked{},weak{};
        int phase=0,freeSteps=0;
    };
    Field field(bool next=false) const;
    bool singularity() const { return stage==8 && !replayOldTarot_ && !oldFinal_; }
    int survivors() const;
    bool released() const;
    int boss() const { return stage%3==2 ? 1+stage/3 : 0; }
    double multiplier() const;
    bool has(int law) const;
    bool hasPath(int path) const;
    int rerollLimit() const { return has(FixedFate)?0:baseRerolls+has(Reserve)+2*has(Probability); }
    int spentRerolls() const { return rerollLimit()-rerolls; }
    bool canFlip() const;
    int price(int slot) const;
    int resale(int slot) const;
    static constexpr int lawPrice(int id) {
        return lawWeights[id]==8?3:lawWeights[id]==4?4:lawWeights[id]==2?6:8;
    }
    static constexpr int piecePrices[Materials]={0,4,5,8,5,6};
    static constexpr int rolePrices[Roles]={0,3,4,5,5,6,6,7,8,8,6,5};
    static constexpr int roleWeights[Roles]={0,8,4,4,4,2,2,2,2,1,2,4};
    static int itemCost(Item item) { return item.role?rolePrices[item.role]:piecePrices[item.material]; }
    bool equipped(Item item,int slot) const {
        return item.role?roles[slot]==item.role:materials[slot]==item.material;
    }
    // 权重为同池单品的相对出现率。普通 / 稀有 / 史诗 / 传说。
    static constexpr int lawWeights[]={
        8,8,4,8,4,8,4,4,4,4,4,2,2,2,4,4,
        2,2,2,2,1,1,2,2,4,1,2,8,2,4,4,2,
        8,4,8,4,8,4,8,4,8,4,
        2,2,4,4,4,4,
        4,2,2,4,4
    };
    static constexpr int pieceWeights[]={0,8,4,1,4,2};
    static constexpr int tarotPrice=5;
    static int pieceOrder(int slot,int number) { return slot*10+number; }
    int history(int offset) const { return offset==1 ? previous_ : earlier_; }
    std::vector<Move> moves(int roll,bool player=true) const;
    Points preview(Move m) const;
    bool act(Action action,int arg=0);
    bool save(const std::filesystem::path&) const;
    bool load(const std::filesystem::path&);
private:
    std::uint32_t seed_,random_;
    // 只保存战斗中能改变的跨关资源。路线、定律和兵种在关内不可更换。
    struct Opening {
        int coins,steps,bonus,rerolls,captures,wins,deaths;
        std::array<int,9> materials;
        std::uint32_t rng;
    } opening_{};
    std::uint32_t rewinds_=0;
    int retryIndex_=-1;
    void rememberOpening();
    struct Event {Action action; int arg;};
    std::vector<Event> events_;
    bool rerolledTurn_=false;
    int sacrifices_=0;
    int previous_=0, earlier_=0, captures_=0,wins_=0,deaths_=0,gold_=0;
    int random(int n);
    void deal();
    // 用有符号身份索引，改号及移位都不改变技能消耗和阵亡顺序。
    std::array<bool,17> used_{};
    std::array<int,17> grave_{};
    int serial_=0;
    std::array<int,2> actions_{};
    std::array<int,17> lastCast_{};
    void place(Move& m,Effect fx);
    int localSwapEvents_=0;
    bool localSwap_=false;
    int oldPortalEvents_=0;
    bool oldPortal_=false;
    int oldStockEvents_=0;
    bool oldStock_=false;
    int dryShelves_=0;
    int recruitWeight(int role) const {
        constexpr int weights[]={6,6,5,6,8};
        static_assert(sizeof(weights)/sizeof(*weights)==Roles-Guardian);
        return oldStock_ || role<Guardian?roleWeights[role]:weights[role-Guardian];
    }
    int originalEvents_=0,originalStage_=-1;
    bool originalDifficulty_=false;
    int oldMaterialEvents_=0;
    bool oldMaterial_=false;
    int oldPactEvents_=0;
    bool oldPact_=false;
    int plainEvents_=0;
    bool plain_=false;
    int patternCount() const { return plain_?Ritual:Patterns; }
    int roleCount() const { return plain_?Guardian:Roles; }
    int fixedStepEvents_=0;
    bool fixedSteps_=false;
    int initialSteps(int node) const {
        return (fixedSteps_?15:baseSteps(node))+3*has(Rewind)-3*has(BorrowedTime);
    }
    void beginStage();
    // 老存档的动作前缀必须用当时的抽卡池和关卡流程重放。
    int legacyEvents_=0;
    bool replayLegacy_=false;
    // 解禁状态只在进入新关时重置。原轨道计数仅用于回放旧版存档。
    bool released_=false;
    int openedWave_=0;
    int orbit_=0,wave_=1,freeSteps_=0;
    bool oldFinal_=false;
    void appendMoves(std::vector<Move>& out,int from,bool player,const Field& hazard) const;
    // v8 及更早存档沿用原先的抽卡权重和卡牌数值重放历史。
    int classicEvents_=0;
    bool classic_=false;
    int locks_=0;
    int oldBoardEvents_=0;
    bool oldBoard_=false;
    unsigned slain_=0;
    std::array<bool,49> fallen_{};
    int fracture() const;
    void terrainTick();
    Move resolve(Move requested,const std::vector<Move>& legal);
    Points evaluate(Move actual,int enemyNumber=0) const;
    int oldRoleEvents_=0;
    bool replayOldRoles_=false;
    int oldTarotEvents_=0;
    bool replayOldTarot_=false;
    int oldPoolEvents_=0;
    bool replayOldPool_=false;
    int oldBalanceEvents_=0,oldTargetStage_=-1;
    bool replayOldBalance_=false;
    int oldShopEvents_=0;
    bool replayOldShop_=false,oldTarotBought_=false;
    void shop();
    void restock();
    int drawPiece(int skip=Plain);
    int drawLaw(int exclude=0);
    void reward();
    void clearStage();
    bool execute(Action,int);
    void computer();
    void finishDuel();
    Run bluePerspective() const;
};
}
