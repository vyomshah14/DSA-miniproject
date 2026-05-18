#include <algorithm>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <queue>
#include <stack>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#else
#define EMSCRIPTEN_KEEPALIVE
#endif

using namespace std;

const int MF = 3, SP = 10, EV = 2;
const double RATE = 0.5;
enum VType { CAR, BIKE, TRUCK, EVCAR };
string typeName(VType t) { return t == CAR ? "CAR" : t == BIKE ? "BIKE" : t == TRUCK ? "TRUCK" : "EV"; }

struct Node {
  string plate; time_t entry; int fl, sl; VType type; bool isEV; Node *next;
  Node(string p, time_t t, int f, int s, VType v, bool e) : plate(p), entry(t), fl(f), sl(s), type(v), isEV(e), next(nullptr) {}
};
struct Log { string plate; time_t entry; double dur, rev; int day, hr; VType type; bool isEV; };
struct Undo { string plate; int fl, sl; bool isEV; };

int nSlot[MF][SP] = {}; bool eSlot[MF][EV] = {}; Node *head = nullptr;
stack<Undo> undoSt; queue<string> ovQ; unordered_set<string> active;
vector<Log> log_; unordered_map<int, vector<int>> G; double surge[7][24];

void setup() {
  for (int f = 0; f < MF; f++) {
    for (int hub : {f + 1, f + 4}) {
      G[0].push_back(hub); G[hub].push_back(0);
      for (int z : {f + 7, f + 10, f + 13}) { G[hub].push_back(z); G[z].push_back(hub); }
    }
    if (f > 0) { G[f + 4].push_back(f + 3); G[f + 3].push_back(f + 4); }
  }
  for (int d = 0; d < 7; d++) for (int h = 0; h < 24; h++) surge[d][h] = ((h >= 8 && h <= 10) || (h >= 17 && h <= 19)) ? 1.5 : 1.0;
}

string nName(int n) {
  if (!n) return "Gate";
  if (n <= 3) return "F" + to_string(n - 1) + "-Elev";
  if (n <= 6) return "F" + to_string(n - 4) + "-Stair";
  if (n <= 9) return "F" + to_string(n - 7) + "-ZoneA";
  if (n <= 12) return "F" + to_string(n - 10) + "-ZoneB";
  return "F" + to_string(n - 13) + "-EV";
}

void bfs(int fl, bool ev) {
  int tgt = ev ? fl + 13 : fl + 7; unordered_map<int, int> par; queue<int> q;
  q.push(0); par[0] = -1;
  while (!q.empty()) {
    int c = q.front(); q.pop(); if (c == tgt) break;
    for (int n : G[c]) if (!par.count(n)) { par[n] = c; q.push(n); }
  }
  vector<int> p; for (int c = tgt; c != -1; c = par[c]) p.push_back(c);
  reverse(p.begin(), p.end()); cout << "  Path: ";
  for (int i = 0; i < (int)p.size(); i++) cout << nName(p[i]) << (i + 1 < (int)p.size() ? " -> " : "\n");
}

double predict(VType t, int day, int hr) {
  double b = t == BIKE ? 30 : t == CAR ? 75 : t == TRUCK ? 120 : 90;
  if (day == 0 || day == 6) b *= 1.3;
  if (hr >= 22 || hr < 6) b *= 0.6;
  return round(b * 10) / 10;
}

void removeNode(const string &pl) {
  Node *c = head, *p = nullptr;
  while (c) { if (c->plate == pl) { (p ? p->next : head) = c->next; delete c; return; } p = c; c = c->next; }
}

void enter(const string &pl, VType type) {
  if (active.count(pl)) { cout << "  [FRAUD] " << pl << " already in lot!\n"; return; }
  bool ev = (type == EVCAR); time_t now = time(0); tm *t = localtime(&now);
  auto assign = [&](int f, int s) {
    Node *nd = new Node(pl, now, f, s, type, ev); nd->next = head; head = nd;
    if (undoSt.size() >= 10) { stack<Undo> tmp; while (!undoSt.empty()) { tmp.push(undoSt.top()); undoSt.pop(); } tmp.pop(); while (!tmp.empty()) { undoSt.push(tmp.top()); tmp.pop(); } }
    undoSt.push({pl, f, s, ev}); active.insert(pl); ovQ.push(pl);
    cout << "  Parked: " << pl << " Floor-" << f << (ev ? " EV-" : " Slot-") << s << "\n";
    bfs(f, ev);
  };
  if (ev) { for (int i = 0; i < MF; i++) for (int j = 0; j < EV; j++) if (!eSlot[i][j]) { eSlot[i][j] = true; assign(i, j); return; } }
  else { for (int i = 0; i < MF; i++) for (int j = 0; j < SP; j++) if (!nSlot[i][j]) { nSlot[i][j] = 1; assign(i, j); return; } }
  cout << "  Lot FULL!\n";
}

void exitV(const string &pl) {
  if (!active.count(pl)) { cout << "  [ERR] Not found: " << pl << "\n"; return; }
  for (Node *c = head; c; c = c->next) {
    if (c->plate != pl) continue;
    time_t now = time(0); double mins = difftime(now, c->entry) / 60.0; if (mins < 1) mins = 60 + rand() % 120;
    tm *t = localtime(&c->entry); double sv = surge[t->tm_wday][t->tm_hour], rev = mins * RATE * sv;
    c->isEV ? eSlot[c->fl][c->sl] = false : nSlot[c->fl][c->sl] = 0;
    log_.push_back({pl, c->entry, mins, rev, t->tm_wday, t->tm_hour, c->type, c->isEV});
    active.erase(pl); cout << "  Exit: " << pl << " | " << (int)mins << " min | Fee: $" << fixed << setprecision(2) << rev << "\n";
    removeNode(pl); return;
  }
}

void undo() {
  if (undoSt.empty()) return;
  auto a = undoSt.top(); undoSt.pop(); a.isEV ? eSlot[a.fl][a.sl] = false : nSlot[a.fl][a.sl] = 0;
  active.erase(a.plate); removeNode(a.plate); cout << "  Undone: " << a.plate << "\n";
}

void showActive() {
  if (!head) { cout << "  Empty.\n"; return; }
  cout << "  " << left << setw(14) << "PLATE" << setw(7) << "FL" << setw(7) << "SLOT" << "TYPE\n  " << string(35, '-') << "\n";
  for (Node *c = head; c; c = c->next) cout << "  " << left << setw(14) << c->plate << setw(7) << c->fl << setw(7) << c->sl << typeName(c->type) << "\n";
}

void showSlots() {
  for (int i = 0; i < MF; i++) {
    cout << "  F" << i << " Slots: "; for (int j = 0; j < SP; j++) cout << (nSlot[i][j] ? 'X' : 'O');
    cout << " | EV: "; for (int j = 0; j < EV; j++) cout << (eSlot[i][j] ? 'X' : 'O'); cout << "\n";
  }
}

void report(bool byR) {
  if (log_.empty()) return;
  vector<Log> tmp = log_; sort(tmp.begin(), tmp.end(), [&](Log &a, Log &b){ return byR ? a.rev > b.rev : a.dur > b.dur; });
  cout << "  " << left << setw(12) << "PLATE" << setw(8) << "MIN" << "FEE\n  " << string(30, '-') << "\n";
  for (auto &e : tmp) cout << "  " << left << setw(12) << e.plate << setw(8) << (int)e.dur << "$" << fixed << setprecision(2) << e.rev << "\n";
}

void searchPlate(const string &pl) {
  bool found = false;
  for (Node *c = head; c; c = c->next) if (c->plate == pl) { cout << "  [ACTIVE] " << pl << " @ F" << c->fl << " S" << c->sl << "\n"; found = true; }
  for (auto &e : log_) if (e.plate == pl) { cout << "  [LOG] " << pl << " | " << (int)e.dur << " min | $" << e.rev << "\n"; found = true; }
  if (!found) cout << "  No records for " << pl << "\n";
}

#ifndef __EMSCRIPTEN__
int main() {
  srand(time(0)); setup(); int ch; string pl;
  while (cout << "\n1.Enter 2.Exit 3.Undo 4.Report 5.Search 6.Active 7.Map 8.Quit\n> " && cin >> ch) {
    if (ch == 1) { cin >> pl; int t; cin >> t; enter(pl, (VType)t); }
    else if (ch == 2) { cin >> pl; exitV(pl); }
    else if (ch == 3) undo();
    else if (ch == 4) report(true);
    else if (ch == 5) { cin >> pl; searchPlate(pl); }
    else if (ch == 6) showActive();
    else if (ch == 7) showSlots();
    else if (ch == 8) break;
  }
  return 0;
}
#endif

extern "C" {
  EMSCRIPTEN_KEEPALIVE void wasm_enter(const char* pl, int t) { enter(string(pl), (VType)t); }
  EMSCRIPTEN_KEEPALIVE void wasm_exitV(const char* pl) { exitV(string(pl)); }
  EMSCRIPTEN_KEEPALIVE void wasm_undo() { undo(); }
  EMSCRIPTEN_KEEPALIVE void wasm_showActive() { showActive(); }
  EMSCRIPTEN_KEEPALIVE void wasm_showSlots() { showSlots(); }
  EMSCRIPTEN_KEEPALIVE void wasm_report(int byR) { report((bool)byR); }
  EMSCRIPTEN_KEEPALIVE void wasm_searchPlate(const char* pl) { searchPlate(string(pl)); }
  EMSCRIPTEN_KEEPALIVE void initSystem() { srand(time(0)); setup(); }
}