#include <iostream>
#include <sstream>
#include <array>
#include <vector>
#include <unordered_map>
#include <queue>
#include <fstream>
#include <chrono>
#include <iomanip>
#include <functional>

using namespace std;

using u64 = uint64_t;

// ---------- упаковка/распаковка для ключей ----------
u64 pack(const array<uint8_t, 16>& a, int SZ) {
    u64 s = 0; for (int i = 0; i < SZ; i++) s |= (u64)a[i] << (4 * i); return s;
}
array<uint8_t, 16> unpack(u64 s, int SZ) {
    array<uint8_t, 16> a{}; for (int i = 0; i < SZ; i++) a[i] = (s >> (4 * i)) & 0xF; return a;
}

// ---------- утилиты поля ----------
inline int row(int i, int N) { return i / N; }
inline int col(int i, int N) { return i % N; }
inline int goalIndex(int v, int N) { return v == 0 ? N * N - 1 : v - 1; }

// ---------- печать ----------
string board_to_string(const array<uint8_t, 16>& a, int N) {
    stringstream ss;
    for (int r = 0; r < N; r++) {
        for (int c = 0; c < N; c++) {
            int t = a[r * N + c];
            if (t == 0) ss << ".";
            else if (t < 10) ss << t;
            else ss << char('A' + (t - 10));
            if (c + 1 < N) ss << " ";
        }
        ss << "\n";
    }
    return ss.str();
}

// ---------- парсинг ввода ----------
bool parse_hex(const string& hex, array<uint8_t, 16>& a, int& N, int& SZ, int& z, string& err) {
    int L = (int)hex.size();
    if (L != 9 && L != 16) {
        err = "Длина hex должна быть 9 (3x3) или 16 (4x4)";
        return false;
    }
    N = (L == 9 ? 3 : 4); 
    SZ = N * N;
    array<int, 16> seen{}; 
    seen.fill(0);
    for (int i = 0; i < SZ; i++) {
        char ch = toupper(hex[i]);
        int v;
        if ('0' <= ch && ch <= '9') v = ch - '0';
        else if ('A' <= ch && ch <= 'F') v = 10 + (ch - 'A');
        else { err = "Недопустимый символ"; return false; }
        if (v >= SZ) { err = "Значение плитки выходит за размер"; return false; }
        if (seen[v]++) { err = "Дубликат плитки"; return false; }
        a[i] = (uint8_t)v;
        if (v == 0) z = i;
    }
    return true;
}

// ---------- проверка решаемости ----------
bool solvable(const array<uint8_t, 16>& a, int N, int SZ, int z) {
    vector<int> v; 
    v.reserve(SZ);
    for (int i = 0; i < SZ; i++)
        if (a[i] != 0)
            v.push_back(a[i]);
    long long inv = 0;
    for (size_t i = 0; i < v.size(); ++i)
        for (size_t j = i + 1; j < v.size(); ++j)
            if (v[i] > v[j])
                inv++;
    if (N % 2 == 1) return (inv % 2) == 0; // 3x3
    int blankRowFromBottom = N - row(z, N);
    return ((inv + blankRowFromBottom) % 2) == 1; // 4x4
}

//эвристика Манхэттен 
struct Heur {
    int N, SZ; int gr[16], gc[16];
    Heur(int n = 4) :N(n), SZ(n* n) {
        for (int v = 0; v < SZ; v++) {
            int gi = goalIndex(v, N);
            gr[v] = gi / N;
            gc[v] = gi % N;
        }
    }
    int manhattan(const array<uint8_t, 16>& a) const {
        int h = 0;
        for (int i = 0; i < SZ; i++) {
            int t = a[i];
            if (!t) continue;
            int r = i / N, c = i % N;
            h += abs(r - gr[t]) + abs(c - gc[t]);
        }
        return h;
    }
    int linear_conflict(const array<uint8_t, 16>& a) const {
        int lc = 0;
        // строки
        for (int r = 0; r < N; r++) {
            int maxc = -1;
            for (int c = 0; c < N; c++) {
                int t = a[r * N + c];
                if (t && gr[t] == r) {
                    int goalc = gc[t];
                    if (goalc > maxc) maxc = goalc;
                    else lc += 2;
                }
            }
        }
        // столбцы
        for (int c = 0; c < N; c++) {
            int maxr = -1;
            for (int r = 0; r < N; r++) {
                int t = a[r * N + c];
                if (t && gc[t] == c) {
                    int goalr = gr[t];
                    if (goalr > maxr) maxr = goalr; 
                    else lc += 2;
                }
            }
        }
        return lc;
    }
    int h(const array<uint8_t, 16>& a) const { return manhattan(a) + linear_conflict(a); }
};

// ---------- восстановление пути ----------
vector<array<uint8_t, 16>> reconstruct(u64 goalKey,
    const unordered_map<u64, pair<u64, char>>& parent,
    int N, int SZ) {
    vector<array<uint8_t, 16>> rev;
    u64 cur = goalKey;
    rev.push_back(unpack(cur, SZ));
    while (true) {
        auto it = parent.find(cur);
        if (it == parent.end()) break;
        u64 prev = it->second.first;
        if (prev == cur) break;
        rev.push_back(unpack(prev, SZ));
        cur = prev;
    }
    reverse(rev.begin(), rev.end());
    return rev;
}

string moves_from_parent(u64 goalKey, const unordered_map<u64, pair<u64, char>>& parent) {
    vector<char> rev;
    u64 cur = goalKey;
    while (true) {
        auto it = parent.find(cur);
        if (it == parent.end()) break;
        auto pr = it->second.first;
        auto mv = it->second.second;
        if (pr == cur) break;
        rev.push_back(mv);
        cur = pr;
    }
    return string(rev.rbegin(), rev.rend());
}

struct Node {
    int f, g; u64 key; int z;
};
struct Cmp {
    bool operator()(const Node& a, const Node& b) const {
        if (a.f != b.f) return a.f > b.f;   
        return a.g < b.g;
    }
};

struct SolveResult {
    bool found = false;
    vector<array<uint8_t, 16>> path;
    string moves;
    size_t expanded = 0;
    double ms = 0.0;
};

//А*
SolveResult run_astar(const array<uint8_t, 16>& start, int N, int SZ, int z) {
    SolveResult R;

    // цель
    array<uint8_t, 16> goal{};
    for (int i = 0; i < SZ - 1; i++) 
        goal[i] = i + 1;
    goal[SZ - 1] = 0;
    u64 goalKey = pack(goal, SZ);

    Heur H(N);

    priority_queue<Node, vector<Node>, Cmp> open;
    unordered_map<u64, int> gscore; 
    gscore.reserve(1 << 20);
    unordered_map<u64, pair<u64, char>> parent; 
    parent.reserve(1 << 20);

    u64 startKey = pack(start, SZ);
    open.push({ H.h(start), 0, startKey, z });
    gscore[startKey] = 0;
    parent[startKey] = { startKey,'?' };

    auto t0 = chrono::steady_clock::now();

    bool found = false; 
    u64 foundKey = 0; 
    int foundZ = z;
    size_t expanded = 0;

    while (!open.empty()) {
        Node cur = open.top(); 
        open.pop();
        if (cur.key == goalKey) { 
            found = true; 
            foundKey = cur.key;
            foundZ = cur.z;
            break;
        }

        array<uint8_t, 16> a = unpack(cur.key, SZ);

        const int dr[4] = { -1,1,0,0 };
        const int dc[4] = { 0,0,-1,1 };
        const char mv[4] = { 'U','D','L','R' };
        int rz = row(cur.z, N), cz = col(cur.z, N);

        for (int k = 0; k < 4; k++) {
            int nr = rz + dr[k], nc = cz + dc[k];
            if (nr < 0 || nr >= N || nc < 0 || nc >= N) continue;
            int nz = nr * N + nc;

            array<uint8_t, 16> b = a;
            swap(b[cur.z], b[nz]);

            u64 key = pack(b, SZ);
            int tentative = cur.g + 1;

            auto it = gscore.find(key);
            if (it == gscore.end() || tentative < it->second) {
                gscore[key] = tentative;
                parent[key] = { cur.key, mv[k] };

                int f = tentative + H.h(b);
                // (BFS) f = g;  (DFS) f = -g и использовать стек (см. твои комменты)
                open.push({ f, tentative, key, nz });
            }
        }
        expanded++;
    }

    R.ms = chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count(); // <-- время

    R.found = found;
    R.expanded = expanded;

    if (found) {
        R.path = reconstruct(foundKey, parent, N, SZ);
        R.moves = moves_from_parent(foundKey, parent);
    }
    return R;
}

// IDA*
SolveResult run_ida_star(const array<uint8_t, 16>& start, int N, int SZ, int z) {
    SolveResult R;
    array<uint8_t, 16> goal{};
    for (int i = 0; i < SZ - 1; i++) 
        goal[i] = i + 1;
    goal[SZ - 1] = 0;
    u64 goalKey = pack(goal, SZ);

    Heur H(N);
    int threshold = H.h(start);

    const int dr[4] = { -1,1,0,0 };
    const int dc[4] = { 0,0,-1,1 };
    const char mvch[4] = { 'U','D','L','R' };
    const int opp[4] = { 1,0,3,2 };

    struct Frame {
        array<uint8_t, 16> state;
        int curZ;
        int g;
        int next_k;
        int prev_move;
        int f_when_enter;
    };

    size_t expanded = 0;
    bool found = false;
    vector<array<uint8_t, 16>> found_path;
    vector<char> found_moves;

    auto t0 = chrono::steady_clock::now();

    while (true) {
        vector<Frame> stack;
        stack.reserve(1024);
        stack.push_back({ start, z, 0, 0, -1, H.h(start) });

        int next_threshold = INT_MAX;

        vector<array<uint8_t, 16>> path;
        vector<char> moves;
        path.push_back(start);

        while (!stack.empty()) {
            Frame& F = stack.back();

            if (F.next_k == 0) {
                int h = H.h(F.state);
                int f = F.g + h;
                F.f_when_enter = f;
                if (f > threshold) {
                    if (f < next_threshold) 
                        next_threshold = f;
                    
                    stack.pop_back();
                    path.pop_back();
                    if (!moves.empty())
                        moves.pop_back();
                    continue;
                }
                if (pack(F.state, SZ) == goalKey) {
                    found = true;
                    found_path = path;
                    found_moves = moves;
                    break;
                }
                expanded++;
            }

            bool pushed_child = false;
            int rz = row(F.curZ, N), cz = col(F.curZ, N);
            for (int k = F.next_k; k < 4; ++k) {
                F.next_k = k + 1;
                if (F.prev_move != -1 && k == opp[F.prev_move]) continue;
                int nr = rz + dr[k], nc = cz + dc[k];
                if (nr < 0 || nr >= N || nc < 0 || nc >= N) continue;
                int nz = nr * N + nc;

                Frame child;
                child.state = F.state;
                swap(child.state[F.curZ], child.state[nz]);
                child.curZ = nz;
                child.g = F.g + 1;
                child.next_k = 0;
                child.prev_move = k;

                stack.push_back(child);
                path.push_back(child.state);
                moves.push_back(mvch[k]);
                pushed_child = true;
                break;
            }

            if (!pushed_child) {
                stack.pop_back();
                if (!path.empty()) path.pop_back();
                if (!moves.empty()) moves.pop_back();
            }

            if (found) break;
        }

        if (found) break;
        if (next_threshold == INT_MAX) break;
        threshold = next_threshold;
    }

    R.ms = chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count();
    R.expanded = expanded;
    R.found = found;
    if (found) {
        R.path = found_path;
        R.moves = string(found_moves.begin(), found_moves.end());
    }
    return R;
}

int main() {
    setlocale(LC_ALL, "ru");

    cout << "Введите позицию (hex, 9 символов для 8-пазла или 16 для 15-пазла). Пример: 123456789ABCDEF0\n";
    string hex;
    if (!(cin >> hex)) return 0;

    array<uint8_t, 16> start{}; int N, SZ, z; string err;
    if (!parse_hex(hex, start, N, SZ, z, err)) {
        cerr << "Ошибка: " << err << "\n"; return 0;
    }
    if (!solvable(start, N, SZ, z)) {
        cerr << "Позиция нерешаема.\n"; return 0;
    }

    SolveResult res = run_astar(start, N, SZ, z);

    if (!res.found) {
        cerr << "Решение не найдено\n";
        return 0;
    }

    // --- вывод результата ---
    ofstream f("solution.txt");
    f << "Algorithm: A*\n";
    f << "Moves: " << res.moves.size() << "\n";
    f << fixed << setprecision(3) << "Time: " << res.ms << " ms\n\n";
    for (size_t i = 0; i < res.path.size(); ++i) {
        f << "Step " << i;
        if (i) f << " (" << res.moves[i - 1] << ")";
        f << "\n" << board_to_string(res.path[i], N) << "\n";
    }
    f.close();

    cout << "Готово. Ходы: " << res.moves.size()
        << ". Время: " << fixed << setprecision(3) << res.ms << " ms. "
        << "Состояния по шагам записаны в solution.txt\n";
    return 0;
}
