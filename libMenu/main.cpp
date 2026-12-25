#include <chrono>
#include <iomanip>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "libMenu/menu.hpp"

using namespace cui;

// ====== グローバル：Navigator（ログ参照で使用） ======
Navigator g_nav;

// ====== 共有状態（設定） ======
struct AppSettings {
    bool darkTheme;
    std::string language;
    AppSettings() : darkTheme(false), language("ja") {}
} g_settings;

// ====== ユーティリティ ======
static void printSettings(std::ostream& out) {
    out << "=== Current Settings ===\n";
    out << "Theme      : " << (g_settings.darkTheme ? "Dark" : "Light") << "\n";
    out << "Language   : " << g_settings.language << "\n";
    out << "========================\n";
}

// ====== 参考の処理関数（検索系） ======
void sampleFunction(ActionContext& ctx) {
    ctx.out << "search branch_id >> ";
    std::string line;
    std::getline(ctx.in, line);
    ctx.out << "[Search] You entered branch_id: " << line << "\n";
}

void searchByDate(ActionContext& ctx) {
    ctx.out << "search date (YYYY-MM-DD) >> ";
    std::string line;
    std::getline(ctx.in, line);
    if (line.size() == 10 && line[4] == '-' && line[7] == '-') {
        ctx.out << "[Search] Date: " << line << " accepted.\n";
    } else {
        ctx.out << "[Search] Invalid date format.\n";
    }
}

// ====== 疑似 長時間処理（進捗表示のみ） ======
void runLongTask(ActionContext& ctx) {
    ctx.out << "Running long task...\n";
    for (int i = 0; i <= 10; ++i) {
        ctx.out << "  progress: " << (i * 10) << "%\r" << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    ctx.out << "\n[Task] Completed.\n";
}

// ====== 設定操作 ======
void toggleTheme(ActionContext& ctx) {
    g_settings.darkTheme = !g_settings.darkTheme;
    ctx.out << "[Settings] Theme toggled to " << (g_settings.darkTheme ? "Dark" : "Light") << ".\n";
    printSettings(ctx.out);
}

void changeLanguage(ActionContext& ctx) {
    ctx.out << "Language code (ja/en/etc.) >> ";
    std::string line;
    std::getline(ctx.in, line);
    if (!line.empty()) {
        g_settings.language = line;
        ctx.out << "[Settings] Language set to " << g_settings.language << ".\n";
    } else {
        ctx.out << "[Settings] Language unchanged.\n";
    }
    printSettings(ctx.out);
}

void showCurrentSettings(ActionContext& ctx) {
    printSettings(ctx.out);
}

// ====== Branches 固定アクション ======
void openBranchTokyo(ActionContext& ctx)   { ctx.out << "[Branches] Selected branch: Tokyo\n"; }
void openBranchOsaka(ActionContext& ctx)   { ctx.out << "[Branches] Selected branch: Osaka\n"; }
void openBranchNagoya(ActionContext& ctx)  { ctx.out << "[Branches] Selected branch: Nagoya\n"; }
void openBranchFukuoka(ActionContext& ctx) { ctx.out << "[Branches] Selected branch: Fukuoka\n"; }

// ====== 動的サブメニュー生成 ======
void buildBranchesMenu(Menu& branches) {
    branches.add(MenuItem::actionItem("Open Tokyo",   &openBranchTokyo));
    branches.add(MenuItem::actionItem("Open Osaka",   &openBranchOsaka));
    branches.add(MenuItem::actionItem("Open Nagoya",  &openBranchNagoya));
    branches.add(MenuItem::actionItem("Open Fukuoka", &openBranchFukuoka));
}

// ====== ログ表示（グローバル g_nav を参照） ======
void showLogs(ActionContext& ctx) {
    const std::vector<InputLogEntry>& logs = g_nav.logs();
    if (logs.empty()) {
        ctx.out << "[ログ] 履歴はありません。\n";
        return;
    }
    ctx.out << "=== 操作ログ ===\n";
    for (size_t i = 0; i < logs.size(); ++i) {
        const InputLogEntry& e = logs[i];
        ctx.out << std::setw(3) << (i + 1) << " : "
                << InputLog::formatTime(e.timestamp) << " | "
                << e.menuPath << " | "
                << "入力=\"" << e.rawInput << "\" | "
                << "番号=" << e.choiceIndex << " | "
                << "状態=" << e.status << "\n";
    }
    ctx.out << "================\n";
}

// ====== ヘルプ表示 ======
void showHelp(ActionContext& ctx) {
    ctx.out << "=== ヘルプ ===\n";
    ctx.out << "1..N - メニュー項目を選択\n";
    ctx.out << "0    - 戻る（サブメニュー）/ 終了（ルート）\n";
    ctx.out << "数字以外の入力は不正として扱われ、メニューが再表示されます。\n";
    ctx.out << "Action の実行後は自動的に同じメニューへ戻ります。\n";
    ctx.out << "==============\n";
}

// ====== About ======
void showAbout(ActionContext& ctx) {
    ctx.out << "CUI メニューシステム\n";
}

int main() {
    // --- メニュー定義 ---
    Menu root("Main");
    Menu search("Search");
    Menu settings("Settings");
    Menu tools("Tools");
    Menu branches("Branches");

    // --- メインメニュー ---
    root.add(MenuItem::submenuItem("Search Menu",   search));
    root.add(MenuItem::submenuItem("Settings Menu", settings));
    root.add(MenuItem::submenuItem("Tools Menu",    tools));
    root.add(MenuItem::actionItem("About", &showAbout));
    root.add(MenuItem::actionItem("Help",  &showHelp));

    // --- Sub メニュー ---
    search.add(MenuItem::actionItem("Search by branch_id", &sampleFunction));
    search.add(MenuItem::actionItem("Search by date",      &searchByDate));

    // Branches
    buildBranchesMenu(branches);
    search.add(MenuItem::submenuItem("Branches", branches));

    // --- Settings メニュー ---
    settings.add(MenuItem::actionItem("Toggle Theme",          &toggleTheme));
    settings.add(MenuItem::actionItem("Change Language",       &changeLanguage));
    settings.add(MenuItem::actionItem("Show Current Settings", &showCurrentSettings));

    // --- Tools メニュー ---
    tools.add(MenuItem::actionItem("Run long task", &runLongTask));
    tools.add(MenuItem::actionItem("Show logs",     &showLogs));

    // --- 実行 ---
    g_nav.run(root);
    return 0;
}
