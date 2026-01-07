// pilnas kursinis sistemu projektavimo.cpp : This file contains the 'main' function. Program execution begins and ends there.
//
#include <iostream>
#include <vector>
#include <string>
#include <memory>
#include <cmath>
#include <climits>
#include <algorithm>
#include <functional>

using namespace std;

namespace Config {
    constexpr int W = 30;
    constexpr int H = 10;

    constexpr int START_BUDGET = 120;
    constexpr int LEAK_LIMIT = 10;

    constexpr int SPAWN_EVERY_TICKS = 3;

    constexpr int WAVES_COUNT = 3;
    constexpr int WAVES[WAVES_COUNT] = { 8, 12, 16 };
}

struct Vec2 {
    int x{}, y{};
    Vec2() = default;
    Vec2(int x_, int y_) : x(x_), y(y_) {}
};

static int manhattan(const Vec2& a, const Vec2& b) {
    return abs(a.x - b.x) + abs(a.y - b.y);
}

class IUpdatable {
public:
    virtual ~IUpdatable() = default;
    virtual void update() = 0;
};

class Enemy : public IUpdatable {
public:
    virtual ~Enemy() = default;

    bool isAlive() const { return hp_ > 0 && !escaped_; }
    bool hasEscaped() const { return escaped_; }

    void takeDamage(int dmg) {
        hp_ -= dmg;
        if (hp_ < 0) hp_ = 0;
    }

    int hp() const { return hp_; }
    Vec2 position() const { return currentPos_; }

    void setPath(const vector<Vec2>* path) { path_ = path; }

    void update() override {
        if (!isAlive()) return;
        moveAlongPath();
    }

protected:
    Enemy(int hp, double speed) : hp_(hp), speed_(speed) {}

private:
    void moveAlongPath() {
        if (!path_ || path_->empty()) return;

        pathPos_ += speed_;
        if (pathPos_ >= (double)path_->size()) {
            escaped_ = true;
            return;
        }
        int idx = (int)floor(pathPos_);
        idx = max(0, min(idx, (int)path_->size() - 1));
        currentPos_ = (*path_)[idx];
    }

    int hp_;
    double speed_;
    double pathPos_ = 0.0;
    bool escaped_ = false;

    Vec2 currentPos_{ 0, 0 };
    const vector<Vec2>* path_ = nullptr;
};

class NormalEnemy final : public Enemy {
public:
    NormalEnemy(int hp, double speed) : Enemy(hp, speed) {}
};

class FastEnemy final : public Enemy {
public:
    FastEnemy(int hp, double speed) : Enemy(hp, speed) {}
};

class TankEnemy final : public Enemy {
public:
    TankEnemy(int hp, double speed) : Enemy(hp, speed) {}
};

class EnemyFactory {
public:
    enum class Type { Normal, Fast, Tank };

    static unique_ptr<Enemy> create(Type t, int waveIndex) {
        const int baseHp = 10 + 3 * waveIndex;
        const double baseSpeed = 0.7 + 0.1 * (waveIndex % 3);

        switch (t) {
        case Type::Normal: return make_unique<NormalEnemy>(baseHp, baseSpeed);
        case Type::Fast:   return make_unique<FastEnemy>(max(1, baseHp - 3), baseSpeed + 0.25);
        case Type::Tank:   return make_unique<TankEnemy>(baseHp + 8, max(0.2, baseSpeed - 0.15));
        }
        return make_unique<NormalEnemy>(baseHp, baseSpeed);
    }
};

class Tower {
public:
    Tower(Vec2 pos, int range, int dmg, int cost, int fireDelay)
        : pos_(pos), range_(range), dmg_(dmg), cost_(cost), fireDelay_(fireDelay) {
    }

    Vec2 pos() const { return pos_; }
    int cost() const { return cost_; }

    void tryShoot(vector<unique_ptr<Enemy>>& enemies) {
        if (cooldown_ > 0) { cooldown_--; return; }

        int bestIdx = -1;
        int bestDist = INT_MAX;

        for (int i = 0; i < (int)enemies.size(); ++i) {
            if (!enemies[i]->isAlive()) continue;
            int d = manhattan(pos_, enemies[i]->position());
            if (d <= range_ && d < bestDist) {
                bestDist = d;
                bestIdx = i;
            }
        }

        if (bestIdx != -1) {
            enemies[bestIdx]->takeDamage(dmg_);
            cooldown_ = fireDelay_;
        }
    }

private:
    Vec2 pos_;
    int range_;
    int dmg_;
    int cost_;
    int fireDelay_;
    int cooldown_ = 0;
};

class Game {
public:
    Game() { buildPath(); }

    void run() {
        printIntro();
        render();

        while (!quit_) {
            if (isDefeat()) { cout << "\n*** PRALAIMEJIMAS ***\n"; break; }
            if (isVictory()) { cout << "\n*** LAIMEJIMAS! ***\n"; break; }

            cout << "\n> ";
            string cmd;
            if (!(cin >> cmd)) break;

            executeCommand(cmd);
        }
    }

    void cmdList() { printTowerTypes(); }
    void cmdQuit() { quit_ = true; }

    void cmdWave() {
        if (!startNextWave()) cout << "Daugiau bangu nera.\n";
        render();
    }

    void cmdNext() {
        ensureWaveStarted();
        tick();
        render();
    }

    void cmdSkip(int n) {
        ensureWaveStarted();
        for (int i = 0; i < n && !isDefeat() && !isVictory(); ++i) tick();
        render();
    }

    void cmdBuild(int type, int x, int y) {
        if (buildTower(type, Vec2{ x, y })) cout << "Pastatyta.\n";
        else cout << "Nepavyko.\n";
        render();
    }

private:
    struct TowerBlueprint { string name; int cost, range, dmg, delay; };
    const vector<TowerBlueprint> towers_{
        {"Arbaletas",  40, 3, 4, 1},
        {"Patranke",   60, 4, 7, 2},
        {"Snaiperis",  90, 6, 12, 3},
    };

    vector<Vec2> path_;
    vector<Tower> placedTowers_;
    vector<unique_ptr<Enemy>> enemies_;

    int budget_ = Config::START_BUDGET;
    int leaked_ = 0;

    int currentWave_ = -1;
    int spawnedInWave_ = 0;
    int spawnTicker_ = 0;

    bool quit_ = false;

    void printIntro() {
        cout << "Sodo gynyba\n";
        printTowerTypes();
        cout << "\nKomandos:\n"
            << "  build <tipas> <x> <y>\n"
            << "  wave\n"
            << "  next\n"
            << "  skip <n>\n"
            << "  list\n"
            << "  quit\n";
    }

    void printTowerTypes() {
        cout << "\nBokstu tipai:\n";
        for (int i = 0; i < (int)towers_.size(); ++i) {
            const auto& t = towers_[i];
            cout << "  " << i << ") " << t.name
                << " | kaina " << t.cost
                << " | nuotolis " << t.range
                << " | zala " << t.dmg
                << " | delsa " << t.delay << "\n";
        }
    }

    void buildPath() {
        path_.clear();
        int mid = Config::H / 2;
        for (int x = 0; x < Config::W; ++x) path_.emplace_back(x, mid);
        for (int y = mid + 1; y < Config::H; ++y) path_.emplace_back(Config::W - 1, y);
    }

    bool startNextWave() {
        if (currentWave_ + 1 >= Config::WAVES_COUNT) return false;
        currentWave_++;
        spawnedInWave_ = 0;
        spawnTicker_ = 0;
        cout << "\n=== Prasideda " << (currentWave_ + 1) << "-oji banga! ===\n";
        return true;
    }

    void ensureWaveStarted() {
        if (currentWave_ == -1) startNextWave();
    }

    bool isDefeat() const { return leaked_ >= Config::LEAK_LIMIT; }

    bool isVictory() const {
        const bool allWavesDone = (currentWave_ == Config::WAVES_COUNT - 1);
        const bool spawnedAll = allWavesDone && (spawnedInWave_ >= Config::WAVES[currentWave_]);
        const bool noneAlive = all_of(enemies_.begin(), enemies_.end(),
            [](const unique_ptr<Enemy>& e) { return !e->isAlive() && !e->hasEscaped(); }
        );
        return spawnedAll && noneAlive;
    }

    bool canPlaceAt(const Vec2& p) const {
        if (p.x < 0 || p.x >= Config::W || p.y < 0 || p.y >= Config::H) return false;
        for (auto& v : path_) if (v.x == p.x && v.y == p.y) return false;
        for (auto& t : placedTowers_) if (t.pos().x == p.x && t.pos().y == p.y) return false;
        return true;
    }

    bool buildTower(int type, const Vec2& p) {
        if (type < 0 || type >= (int)towers_.size()) return false;
        if (!canPlaceAt(p)) return false;
        const auto& bp = towers_[type];
        if (budget_ < bp.cost) return false;

        placedTowers_.emplace_back(p, bp.range, bp.dmg, bp.cost, bp.delay);
        budget_ -= bp.cost;
        return true;
    }

    void maybeSpawnEnemy() {
        if (currentWave_ < 0) return;
        if (spawnedInWave_ >= Config::WAVES[currentWave_]) return;
        if ((spawnTicker_++ % Config::SPAWN_EVERY_TICKS) != 0) return;

        EnemyFactory::Type t = EnemyFactory::Type::Normal;
        if (spawnedInWave_ % 5 == 2) t = EnemyFactory::Type::Fast;
        if (spawnedInWave_ % 7 == 3) t = EnemyFactory::Type::Tank;

        auto e = EnemyFactory::create(t, currentWave_);
        e->setPath(&path_);
        enemies_.push_back(std::move(e));
        spawnedInWave_++;
    }

    void tick() {
        for (auto& t : placedTowers_) t.tryShoot(enemies_);

        for (auto& e : enemies_) {
            bool aliveBefore = e->isAlive();
            e->update();
            if (aliveBefore && e->hasEscaped()) leaked_++;
        }

        enemies_.erase(remove_if(enemies_.begin(), enemies_.end(),
            [](const unique_ptr<Enemy>& e) { return (!e->isAlive()) || e->hasEscaped(); }
        ), enemies_.end());

        maybeSpawnEnemy();
    }

    void render() {
        vector<string> grid(Config::H, string(Config::W, '.'));
        for (auto& v : path_) grid[v.y][v.x] = '#';

        Vec2 garden = path_.back();
        grid[garden.y][garden.x] = 'G';

        for (auto& t : placedTowers_) grid[t.pos().y][t.pos().x] = 'T';
        for (auto& e : enemies_) {
            Vec2 p = e->position();
            if (p.x >= 0 && p.x < Config::W && p.y >= 0 && p.y < Config::H) grid[p.y][p.x] = 'E';
        }

        cout << "\nBiudzetas: " << budget_
            << " | Banga: " << (currentWave_ == -1 ? 0 : currentWave_ + 1) << "/" << Config::WAVES_COUNT
            << " | Istruke: " << leaked_ << "/" << Config::LEAK_LIMIT
            << " | Priesu: " << enemies_.size() << "\n";

        for (auto& row : grid) cout << row << "\n";
    }

    class ICommand {
    public:
        virtual ~ICommand() = default;
        virtual void exec(Game& g) = 0;
    };

    class CmdList final : public ICommand { void exec(Game& g) override { g.cmdList(); } };
    class CmdQuit final : public ICommand { void exec(Game& g) override { g.cmdQuit(); } };
    class CmdWave final : public ICommand { void exec(Game& g) override { g.cmdWave(); } };
    class CmdNext final : public ICommand { void exec(Game& g) override { g.cmdNext(); } };

    class CmdSkip final : public ICommand {
    public:
        explicit CmdSkip(int n) : n_(n) {}
        void exec(Game& g) override { g.cmdSkip(n_); }
    private:
        int n_;
    };

    class CmdBuild final : public ICommand {
    public:
        CmdBuild(int t, int x, int y) : t_(t), x_(x), y_(y) {}
        void exec(Game& g) override { g.cmdBuild(t_, x_, y_); }
    private:
        int t_, x_, y_;
    };

    void executeCommand(const string& cmd) {
        unique_ptr<ICommand> c;

        if (cmd == "list") c = make_unique<CmdList>();
        else if (cmd == "quit") c = make_unique<CmdQuit>();
        else if (cmd == "wave") c = make_unique<CmdWave>();
        else if (cmd == "next") c = make_unique<CmdNext>();
        else if (cmd == "skip") {
            int n; cin >> n;
            c = make_unique<CmdSkip>(n);
        }
        else if (cmd == "build") {
            int t, x, y; cin >> t >> x >> y;
            c = make_unique<CmdBuild>(t, x, y);
        }
        else {
            cout << "Nezinoma komanda.\n";
            return;
        }

        c->exec(*this);
    }
};

class TestRunner {
public:
    void runAll() {
        int passed = 0;

        passed += test("Manhattan distance", [] {
            Vec2 a{ 5, 5 }, b{ 8, 9 };
            if (manhattan(a, b) != 7) throw runtime_error("Expected 7");
            });

        passed += test("Enemy takes damage", [] {
            NormalEnemy e(10, 0.0);
            e.takeDamage(4);
            if (e.hp() != 6) throw runtime_error("HP should be 6");
            });

        passed += test("Enemy cannot go below 0 hp", [] {
            NormalEnemy e(3, 0.0);
            e.takeDamage(999);
            if (e.hp() != 0) throw runtime_error("HP should be 0");
            });

        passed += test("Factory creates enemies", [] {
            auto n = EnemyFactory::create(EnemyFactory::Type::Normal, 0);
            auto f = EnemyFactory::create(EnemyFactory::Type::Fast, 0);
            auto t = EnemyFactory::create(EnemyFactory::Type::Tank, 0);
            if (!n || !f || !t) throw runtime_error("Null enemy");
            });

        passed += test("Enemy can escape", [] {
            vector<Vec2> path;
            for (int i = 0; i < 3; ++i) path.emplace_back(i, 0);
            auto e = EnemyFactory::create(EnemyFactory::Type::Fast, 0);
            e->setPath(&path);
            for (int i = 0; i < 20; ++i) e->update();
            if (!e->hasEscaped()) throw runtime_error("Should have escaped");
            });

        passed += test("Tower damages enemy in range", [] {
            vector<Vec2> path;
            for (int i = 0; i < 5; ++i) path.emplace_back(i, 0);

            auto e = make_unique<NormalEnemy>(10, 0.0);
            e->setPath(&path);
            e->update();

            vector<unique_ptr<Enemy>> enemies;
            enemies.push_back(std::move(e));

            Tower t(Vec2{ 0, 1 }, 2, 4, 40, 0);
            t.tryShoot(enemies);
            if (enemies[0]->hp() != 6) throw runtime_error("Enemy should have 6 hp");
            });

        passed += test("Tower does not shoot out of range", [] {
            vector<Vec2> path;
            for (int i = 0; i < 5; ++i) path.emplace_back(i, 0);

            auto e = make_unique<NormalEnemy>(10, 0.0);
            e->setPath(&path);
            e->update();

            vector<unique_ptr<Enemy>> enemies;
            enemies.push_back(std::move(e));

            Tower t(Vec2{ 0, 5 }, 2, 4, 40, 0);
            t.tryShoot(enemies);
            if (enemies[0]->hp() != 10) throw runtime_error("HP should stay 10");
            });

        passed += test("Tower cooldown", [] {
            vector<Vec2> path;
            for (int i = 0; i < 5; ++i) path.emplace_back(i, 0);

            auto e = make_unique<NormalEnemy>(20, 0.0);
            e->setPath(&path);
            e->update();

            vector<unique_ptr<Enemy>> enemies;
            enemies.push_back(std::move(e));

            Tower t(Vec2{ 0, 1 }, 2, 4, 40, 2);
            t.tryShoot(enemies);
            t.tryShoot(enemies);
            t.tryShoot(enemies);
            t.tryShoot(enemies);

            if (enemies[0]->hp() != 12) throw runtime_error("Expected hp 12");
            });

        cout << "\nTESTAI: " << passed << "/8 praejo.\n";
    }

private:
    int test(const string& name, const function<void()>& fn) {
        try {
            fn();
            cout << "[OK] " << name << "\n";
            return 1;
        }
        catch (const exception& e) {
            cout << "[FAIL] " << name << " -> " << e.what() << "\n";
            return 0;
        }
    }
};

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    if (argc >= 2 && string(argv[1]) == "--test") {
        TestRunner tr;
        tr.runAll();
        return 0;
    }

    Game g;
    g.run();
    return 0;
}
