// libConf のモジュールテスト
//
// ConfigManager の現状の動作を固定する。サンプル（libConf/main.cpp）とは別物。
// 設定ファイルの場所はカレントディレクトリの config/ に固定されているため、
// テストごとに一時ディレクトリを作って移動し、終わったら元へ戻して削除する。
// 実行環境は Linux（POSIX）を前提とする。
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#include "doctest/doctest.h"
#include "libConf/conf.hpp"

namespace {

const char *const BOOT = "config/boot.conf";
const char *const LIVE = "config/live.conf";

// 一時ディレクトリへ移動し、デストラクタで元のディレクトリへ戻して削除する
class TempCwd {
public:
  TempCwd() : original_(), dir_() {
    char buf[4096];
    REQUIRE(nullptr != getcwd(buf, sizeof(buf)));
    original_ = buf;
    char tmpl[] = "/tmp/libconf_test_XXXXXX";
    REQUIRE(nullptr != mkdtemp(tmpl));
    dir_ = tmpl;
    REQUIRE(0 == chdir(dir_.c_str()));
  }
  ~TempCwd() {
    std::remove(BOOT);
    std::remove(LIVE);
    rmdir("config");
    if (0 == chdir(original_.c_str())) {
      rmdir(dir_.c_str());
    }
  }
  TempCwd(const TempCwd &) = delete;
  TempCwd &operator=(const TempCwd &) = delete;

private:
  std::string original_;
  std::string dir_;
};

// std::cout / std::cerr の出力を取り込む（デストラクタで元に戻す）
class CaptureOutput {
public:
  CaptureOutput()
      : out_(), err_(), oldOut_(std::cout.rdbuf(out_.rdbuf())),
        oldErr_(std::cerr.rdbuf(err_.rdbuf())) {}
  ~CaptureOutput() {
    std::cout.rdbuf(oldOut_);
    std::cerr.rdbuf(oldErr_);
  }
  CaptureOutput(const CaptureOutput &) = delete;
  CaptureOutput &operator=(const CaptureOutput &) = delete;

  std::string out() const { return out_.str(); }
  std::string err() const { return err_.str(); }

private:
  std::ostringstream out_;
  std::ostringstream err_;
  std::streambuf *oldOut_;
  std::streambuf *oldErr_;
};

bool exists(const std::string &path) {
  struct stat info;
  return 0 == stat(path.c_str(), &info);
}

bool isDirectory(const std::string &path) {
  struct stat info;
  return 0 == stat(path.c_str(), &info) && S_ISDIR(info.st_mode);
}

std::string readFile(const std::string &path) {
  std::ifstream ifs(path.c_str());
  std::ostringstream oss;
  oss << ifs.rdbuf();
  return oss.str();
}

void writeFile(const std::string &path, const std::string &text) {
  std::ofstream ofs(path.c_str());
  ofs << text;
}

void makeConfigDir() { REQUIRE(0 == mkdir("config", 0777)); }

// 更新日時を変える。秒単位の比較なので、待たずに現在時刻から offset 秒ずらす
void setMtime(const std::string &path, long offset) {
  struct utimbuf times;
  times.actime = std::time(nullptr) + offset;
  times.modtime = times.actime;
  REQUIRE(0 == utime(path.c_str(), &times));
}

bool contains(const std::string &text, const std::string &part) {
  return std::string::npos != text.find(part);
}

} // namespace

TEST_CASE("ConfigManager: config/ がなければ作り、既定値で boot.conf と live.conf を作る") {
  TempCwd cwd;
  CaptureOutput capture;

  ConfigManager conf;

  CHECK(isDirectory("config"));
  CHECK(exists(BOOT));
  CHECK(exists(LIVE));
  CHECK(contains(capture.out(), "[Config] Creating default boot config."));
  CHECK(contains(capture.out(), "[Config] Creating default live config."));

  const ConfData &data = conf.get();
  CHECK(data.exec_mode == 1);
  CHECK(data.log_level == 0);
  CHECK(data.retry_limit == 2);
  CHECK(data.check_limit == 2);
  CHECK(data.threshold_val == 10);
  CHECK(data.timeout_ms == 20);
  CHECK(data.interval_step == 3);
  CHECK(data.do_skip == 1);
  CHECK(data.enable_dev_a == 1);
  CHECK(data.enable_dev_b == 0);
  CHECK(data.port_id == 1);
}

TEST_CASE("ConfigManager: 作成したファイルは見出しと、定義順の項目・説明コメントを持つ") {
  TempCwd cwd;
  CaptureOutput capture;
  ConfigManager conf;

  const std::string boot = readFile(BOOT);
  CHECK(0 == boot.rfind("# Default Boot Settings\n", 0));
  CHECK(contains(boot, "# [ retry_limit ]\n"));
  CHECK(contains(boot, "# 用途       : 再試行回数の上限。通信制御用。\n"));
  CHECK(contains(boot, "# 未使用可否 : 未使用。\n"));
  CHECK(contains(boot, "# Default    : 2\n"));
  CHECK(contains(boot, "\nretry_limit=2\n"));
  CHECK(boot.find("exec_mode=") < boot.find("retry_limit="));
  CHECK(boot.find("retry_limit=") < boot.find("port_id="));
  // 末尾に余分な空行を出さない
  CHECK(boot.substr(boot.size() - 10) == "port_id=1\n");

  CHECK(0 == readFile(LIVE).rfind("# Runtime Live Settings\n", 0));
}

TEST_CASE("ConfigManager: boot.conf の後に live.conf を読み、後から読んだ値が優先される") {
  TempCwd cwd;
  makeConfigDir();
  writeFile(BOOT, "retry_limit=5\ntimeout_ms=100\n");
  writeFile(LIVE, "retry_limit=7\n");
  CaptureOutput capture;

  ConfigManager conf;

  CHECK(conf.get().retry_limit == 7);
  CHECK(conf.get().timeout_ms == 100);
  CHECK(conf.get().exec_mode == 1); // どちらにもない項目は既定値
  CHECK_FALSE(contains(capture.out(), "Creating default"));
}

TEST_CASE("ConfigManager: live.conf がなければ、boot.conf を読んだ後の値で作る") {
  TempCwd cwd;
  makeConfigDir();
  writeFile(BOOT, "retry_limit=5\n");
  CaptureOutput capture;

  ConfigManager conf;

  CHECK(conf.get().retry_limit == 5);
  CHECK(contains(readFile(LIVE), "\nretry_limit=5\n"));
  CHECK(contains(capture.out(), "[Config] Creating default live config."));
  CHECK_FALSE(contains(capture.out(), "Creating default boot config."));
}

TEST_CASE("ConfigManager: 書式（前後の空白、コメント、空行、未定義の項目、= のない行）") {
  TempCwd cwd;
  makeConfigDir();
  writeFile(BOOT, "# コメント\n"
                  "\n"
                  "  retry_limit  =  9  \n"
                  "unknown_key=3\n"
                  "no equal sign\n"
                  "timeout_ms=-4\r\n");
  writeFile(LIVE, "");
  CaptureOutput capture;

  ConfigManager conf;

  CHECK(conf.get().retry_limit == 9);
  CHECK(conf.get().timeout_ms == -4);
  CHECK(capture.err().empty());
}

TEST_CASE("ConfigManager: 整数として末尾まで読めない値は無視し、変更前の値を保つ") {
  TempCwd cwd;
  makeConfigDir();
  writeFile(BOOT, "retry_limit=12abc\n"
                  "check_limit=1.5\n"
                  "threshold_val=abc\n"
                  "timeout_ms=\n"
                  "interval_step=99999999999\n");
  writeFile(LIVE, "");
  CaptureOutput capture;

  ConfigManager conf;

  CHECK(conf.get().retry_limit == 2);
  CHECK(conf.get().check_limit == 2);
  CHECK(conf.get().threshold_val == 10);
  CHECK(conf.get().timeout_ms == 20);
  CHECK(conf.get().interval_step == 3);

  const std::string err = capture.err();
  CHECK(contains(err, "[Config] Invalid value ignored: retry_limit=12abc"));
  CHECK(contains(err, "[Config] Invalid value ignored: check_limit=1.5"));
  CHECK(contains(err, "[Config] Invalid value ignored: threshold_val=abc"));
  CHECK(contains(err, "[Config] Invalid value ignored: timeout_ms="));
  CHECK(contains(err, "[Config] Out of range value ignored: interval_step=99999999999"));
}

TEST_CASE("ConfigManager: checkAndReload は live.conf の更新日時が変わったときだけ再読込する") {
  TempCwd cwd;
  makeConfigDir();
  writeFile(BOOT, "retry_limit=5\n");
  writeFile(LIVE, "retry_limit=6\n");
  CaptureOutput capture;
  ConfigManager conf;
  REQUIRE(conf.get().retry_limit == 6);

  SUBCASE("変更がなければ false") {
    CHECK_FALSE(conf.checkAndReload());
    CHECK(conf.get().retry_limit == 6);
  }
  SUBCASE("変更があれば再読込して true、続けて呼ぶと false") {
    writeFile(LIVE, "retry_limit=8\n");
    setMtime(LIVE, 10);

    CHECK(conf.checkAndReload());
    CHECK(conf.get().retry_limit == 8);
    CHECK(contains(capture.out(), "[Config] Detected change. Reloading..."));
    CHECK_FALSE(conf.checkAndReload());
  }
  SUBCASE("再読込では live.conf にない項目を変えない（boot.conf は読み直さない）") {
    writeFile(BOOT, "retry_limit=1\ntimeout_ms=50\n");
    writeFile(LIVE, "check_limit=4\n");
    setMtime(LIVE, 10);

    CHECK(conf.checkAndReload());
    CHECK(conf.get().retry_limit == 6);
    CHECK(conf.get().timeout_ms == 20);
    CHECK(conf.get().check_limit == 4);
  }
  SUBCASE("live.conf を削除すると false") {
    REQUIRE(0 == std::remove(LIVE));
    CHECK_FALSE(conf.checkAndReload());
    CHECK(conf.get().retry_limit == 6);
  }
}

TEST_CASE("ConfigManager: 作成した live.conf は、作成直後の checkAndReload で再読込しない") {
  TempCwd cwd;
  CaptureOutput capture;
  ConfigManager conf;

  CHECK_FALSE(conf.checkAndReload());
}
