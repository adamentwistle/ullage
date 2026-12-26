// Real commands in a private terminal, watched only below this process.
#include <gtest/gtest.h>
#include <pty.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <thread>
#include "watch.hpp"
using namespace ullage; namespace fs = std::filesystem;
namespace {
double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
struct Watched : testing::Test {
    fs::path dir; int shell = 0, tty = -1; std::unique_ptr<Watcher> w;
    void SetUp() override { char t[] = "/tmp/ullage-test.XXXXXX"; dir = mkdtemp(t); Watching how; how.root = getpid(), how.patience = 1.5, how.stillAfter = 2.5; w = std::make_unique<Watcher>(how); }
    void TearDown() override { if (shell) kill(-shell, SIGKILL), kill(shell, SIGKILL), waitpid(shell, nullptr, 0); if (tty >= 0) close(tty); fs::remove_all(dir); }
    void file(const char *name, size_t megabytes) { std::ofstream f(dir / name, std::ios::binary); const std::string mb(1 << 20, 'x'); for (size_t i = 0; i < megabytes; ++i) f << mb; f.close(); ASSERT_TRUE(f) << "could not write the test file: is /tmp full?"; }
    void run(const std::string &c) { shell = forkpty(&tty, nullptr, nullptr, nullptr); if (!shell) { if (chdir(dir.c_str())) _exit(2); execlp("bash", "bash", "--norc", "--noprofile", "-c", ("set -m; " + c).c_str(), nullptr); _exit(1); } }
    // Watches until the job ends or time is up. Returns everything said about it.
    std::vector<Job> follow(double most) { std::vector<Job> all; const double t0 = now(); while (now() - t0 < most) { bool over = false; for (Job &j : w->look(now())) all.push_back(j), over |= j.state >= State::Full; if (over) break; std::this_thread::sleep_for(std::chrono::milliseconds(120)); } return all; }
};
const char *kRead = "python3 -c \"import time,sys\nf=open(sys.argv[1],'rb')\nwhile f.read(1000000): time.sleep(float(sys.argv[2]))\" ";
}
TEST_F(Watched, LevelFollowsAFileBeingRead) {
    file("a.bin", 50); run(std::string(kRead) + "a.bin .08"); const auto all = follow(20); ASSERT_GT(all.size(), 5u); double last = 0; for (const Job &j : all) if (j.level) { EXPECT_GE(*j.level, last); last = *j.level; }
    EXPECT_EQ(all.back().state, State::Full); EXPECT_EQ(all.back().about, "a.bin"); for (const Job &j : all) { if (j.state == State::Filling) { EXPECT_NEAR(*j.level, j.age / all.back().age, .15); } }
}
TEST_F(Watched, StoppedEarlyIsNotFinished) { file("a.bin", 120); run("timeout 7 " + std::string(kRead) + "a.bin .1"); const auto all = follow(12); ASSERT_FALSE(all.empty()); EXPECT_EQ(all.back().state, State::Short); }
TEST_F(Watched, SaysNothingAboutLevelWhenReadingJumpsAbout) { file("a.bin", 40); run("python3 -c \"import time,random\nf=open('a.bin','rb')\nfor i in range(90):\n f.seek(random.randrange(39000000)); f.read(900000); time.sleep(.08)\""); const auto all = follow(20); ASSERT_FALSE(all.empty()); for (const Job &j : all) EXPECT_FALSE(j.level); EXPECT_EQ(all.back().state, State::Over); }
TEST_F(Watched, SleepingIsNotAJob) { run("sleep 4"); EXPECT_TRUE(follow(5).empty()); }
TEST_F(Watched, NoticesAStall) { file("a.bin", 90); run("python3 -c \"import time\nf=open('a.bin','rb')\nfor i in range(60): f.read(1000000); time.sleep(.1)\ntime.sleep(20)\""); bool still = false; for (const Job &j : follow(13)) still |= j.state == State::Still && j.level && !j.left; EXPECT_TRUE(still); }
TEST_F(Watched, OnePipelineIsOneJob) { file("a.bin", 50); run("cat a.bin | python3 -c \"import sys,time\nwhile sys.stdin.buffer.read(1000000): time.sleep(.08)\" | cat"); int id = 0; const auto all = follow(15); ASSERT_FALSE(all.empty()); for (const Job &j : all) { if (!id) id = j.id; EXPECT_EQ(j.id, id); } EXPECT_EQ(all.back().state, State::Full); }
TEST_F(Watched, AFolderCountsAsAWhole) { fs::create_directory(dir / "many"); for (int i = 0; i < 12; ++i) file(("many/" + std::to_string(i)).c_str(), 5); run("tar cf - many | python3 -c \"import sys,time\nwhile sys.stdin.buffer.read(1000000): time.sleep(.07)\""); const auto all = follow(15); ASSERT_FALSE(all.empty()); bool half = false; for (const Job &j : all) half |= j.level && *j.level > .4 && *j.level < .6; EXPECT_TRUE(half); EXPECT_EQ(all.back().state, State::Full); }
TEST_F(Watched, SortIsNeverGivenALevel) { file("a.bin", 5); run("python3 -c \"pass\"; bash -c 'exec -a sort python3 -c \"import time;f=open(\\\"a.bin\\\",\\\"rb\\\");[(f.read(90000),sum(range(900000)),time.sleep(.03)) for _ in range(50)]\"'"); for (const Job &j : follow(10)) EXPECT_FALSE(j.level); }
TEST_F(Watched, LooksOnlyBelowTheProcessItIsGiven) { Watching how; how.root = 999999999, how.patience = 0; Watcher other(how); run("python3 -c 'while 1: pass'"); for (int i = 0; i < 25; ++i) { EXPECT_TRUE(other.look(now()).empty()); std::this_thread::sleep_for(std::chrono::milliseconds(80)); } }
TEST_F(Watched, AServerIsNotAJob) { run("python3 -c \"import socket,time\ns=socket.create_server(('127.0.0.1',0))\nt=time.time()\nwhile time.time()-t<6: pass\ntime.sleep(9)\""); EXPECT_TRUE(follow(11).empty()); }
TEST_F(Watched, AJobThatBecomesAServerIsPutAside) { run("python3 -c \"import socket,time\nt=time.time()\nwhile time.time()-t<8: pass\ns=socket.create_server(('127.0.0.1',0))\ntime.sleep(12)\""); const auto all = follow(17); ASSERT_FALSE(all.empty()); int aside = 0; for (const Job &j : all) aside += j.aside; EXPECT_EQ(aside, 1); EXPECT_TRUE(all.back().aside); }
TEST_F(Watched, TwoFilesReadByAnUnknownProgramGiveNoLevel) { file("a.bin", 20); file("b.bin", 50); run("python3 -c \"import time;[[time.sleep(.1) for b in iter(lambda:f.read(1000000),b'')] for f in [open('a.bin','rb'),open('b.bin','rb')]]\""); const auto all = follow(15); ASSERT_FALSE(all.empty()); for (const Job &j : all) EXPECT_FALSE(j.level); EXPECT_EQ(all.back().state, State::Over); }
TEST_F(Watched, FilesTakenInTurnAreOneLevel) { file("a.bin", 60); file("b.bin", 60); run("cat a.bin b.bin | python3 -c \"import sys,time\nwhile sys.stdin.buffer.read(1000000): time.sleep(.08)\""); const auto all = follow(15); ASSERT_FALSE(all.empty()); double last = 0; bool part = false; for (const Job &j : all) if (j.level) { EXPECT_GE(*j.level, last); last = *j.level; part |= last > .3 && last < .7; } EXPECT_TRUE(part); EXPECT_EQ(all.back().state, State::Full); for (const Job &j : all) if (j.state == State::Filling) { EXPECT_NEAR(*j.level, j.age / all.back().age, .15); } }
TEST_F(Watched, AFinishInARushIsNotCalledStopped) { file("a.bin", 60); run("python3 -c \"import time\nf=open('a.bin','rb')\nfor i in range(57): f.read(1048576); time.sleep(.08)\nf.read()\""); const auto all = follow(15); ASSERT_FALSE(all.empty()); EXPECT_NE(all.back().state, State::Short); }
