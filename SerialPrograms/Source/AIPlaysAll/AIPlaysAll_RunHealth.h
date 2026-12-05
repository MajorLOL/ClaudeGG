/*  AIPlaysAll Run Health
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 *  Whether nothing strange happens during a run: every 10 seconds a thread of
 *  its own measures the program's memory and the PC's, the processor of the
 *  program and of the PC, the program's threads and handles (and GDI objects
 *  on Windows), the free room on the disk and the frames a second of the
 *  capture card and of the phone's picture. It costs next to nothing: a few
 *  calls to the system, no pictures.
 *
 *  -   The log gets one line every 10 minutes (the memory watch of
 *      AIPlaysAll_MemoryWatch did that for the memory only), and an orange
 *      line as soon as something runs away (the rules: HealthRules), once
 *      for each kind in a run.
 *  -   "Copy for Claude" and the test log zip get a block "## Run health"
 *      (start, highest, now of each, and the warnings); the zip also gets
 *      run-health.csv, one row a minute. A tester sends it along without
 *      doing anything for it.
 *  -   The programs page shows one quiet line next to the title of the log
 *      ("RAM 812 MB, CPU 23%, 60 fps"), orange while a warning holds.
 *
 */

#ifndef PokemonAutomation_AIPlaysAll_RunHealth_H
#define PokemonAutomation_AIPlaysAll_RunHealth_H

#include <stdint.h>
#include <set>
#include <string>
#include <vector>
#include <QString>
#include <QStringList>

namespace PokemonAutomation{

struct VideoFrameListener;

namespace AIPlaysAll{


//  One measurement. -1 (or 0 for the totals): not known on this system.
struct HealthSample{
    double t = 0;                   //  seconds since the watch started
    qint64 msec = 0;                //  the clock (ms since the epoch), for the times shown
    uint64_t program_memory = 0;    //  bytes in RAM (working set)
    uint64_t program_committed = 0; //  bytes committed (what a leak grows)
    uint64_t pc_used = 0;           //  bytes of RAM in use on the PC
    uint64_t pc_total = 0;
    double program_cpu = -1;        //  percent of the whole PC (all cores)
    double pc_cpu = -1;             //  percent
    int64_t threads = -1;
    int64_t handles = -1;           //  Windows: handles; Linux: open files
    int64_t gdi = -1;               //  Windows: GDI objects (at most 10,000 a program)
    int64_t disk_free = -1;         //  bytes free on the disk of the program
    double card_fps = -1;           //  0: no frames now; -1: never had a card
    double phone_fps = -1;          //  pictures of the phone a second; -1: none
};

enum class HealthWarning{
    MEMORY_GROWS,       //  the program's memory keeps on growing
    PC_MEMORY_FULL,     //  the PC's memory above 90% for 2 minutes
    PC_CPU_FULL,        //  the PC's processor above 95% for 5 minutes
    THREADS_GROW,       //  the program's threads keep on growing
    HANDLES_GROW,       //  its handles or GDI objects keep on growing (or GDI near the limit)
    DISK_LOW,           //  less than 2 GB free
    CARD_FPS_LOW,       //  the card gives less than half its normal frames for 30 s
};

//  "memory_grows", ... (the CSV, the tests).
const char* health_warning_code(HealthWarning warning);


//  The rules and the summary, apart from the clock and the system calls, so
//  that the tests can feed them samples.
class HealthRules{
public:
    //  The warnings that start with this sample (each kind once in a run).
    std::vector<HealthWarning> add(const HealthSample& sample);
    //  A new run: each warning may come again.
    void new_run(const std::string& program);

    //  The English line for the log, with what made "warning" go off.
    std::string warning_text(HealthWarning warning) const;
    //  The line for the log every 10 minutes.
    std::string log_line() const;
    //  The block of the debug report, without its title.
    QStringList summary_lines() const;
    //  One row a minute (the last 48 hours), with a header.
    QString csv() const;
    //  The quiet line of the programs page ("RAM 812 MB, CPU 23%, 60 fps");
    //  empty before the first sample. "warning": something runs away now.
    QString status_text(bool& warning) const;

    size_t samples() const{ return m_count; }
    const HealthSample& last() const{ return m_last; }

private:
    struct Stat{
        double first = 0;
        double low = 0;
        double high = 0;
        double now = 0;
        double sum = 0;
        size_t count = 0;
        void add(double value);
    };
    //  One point a minute of what can leak, for "keeps on growing".
    struct Minute{
        double t;
        double committed;
        double threads;
        double handles;
        double gdi;
    };
    struct Fired{
        HealthWarning warning;
        qint64 msec;
        std::string text;
    };
    struct Row{
        HealthSample sample;
        double program_cpu_sum = 0;
        double pc_cpu_sum = 0;
        int cpu_count = 0;
    };

    bool minute_ago(double Minute::*field, double minutes_ago, double& value) const;
    bool keeps_growing(double Minute::*field, double at_least, double factor) const;
    static bool held_for(bool now, double& since, double t, double seconds);
    void fire(HealthWarning warning, std::vector<HealthWarning>& out);

    HealthSample m_first;
    HealthSample m_last;
    size_t m_count = 0;
    Stat m_program_memory, m_program_committed, m_pc_memory_pct;
    Stat m_program_cpu, m_pc_cpu;
    Stat m_threads, m_handles, m_gdi, m_disk, m_card, m_phone;
    std::vector<Minute> m_minutes;      //  the last 61 minutes
    Minute m_floor{-1, -1, -1, -1, -1}; //  the lowest of each after the warm-up (t < 0: none yet)
    double m_next_minute = 0;
    double m_pc_memory_since = -1;
    double m_pc_cpu_since = -1;
    double m_card_low_since = -1;
    std::vector<double> m_card_recent;  //  the last 10 minutes of frames a second (above 0)
    double m_card_normal = 0;
    std::set<HealthWarning> m_fired_in_run;
    std::set<HealthWarning> m_active;   //  fired, and its cause holds still
    std::vector<Fired> m_fired;         //  all, for the report
    std::vector<std::string> m_runs;    //  "17:46 FRLG AutoStory"
    std::vector<Row> m_rows;
    Row m_row;
};


//  The watch of this program: started once by start_memory_watch() (Main.cpp).
void start_run_health();
//  The programs page starts a program.
void run_health_new_run(const std::string& program);
//  For a VideoSession (add_frame_listener): counts the frames of the card.
VideoFrameListener& run_health_frame_listener();
//  A frame of the capture card ("stream_time_us": its time in the stream, -1:
//  none; a frame handed on twice counts once).
void run_health_card_frame(qint64 stream_time_us);
//  A picture of the phone came.
void run_health_phone_frame();

//  The block "## Run health" of a debug report (with the title); empty when
//  nothing was measured (a test run).
QStringList run_health_report_lines();
//  run-health.csv for the test log zip; empty when nothing was measured.
QString run_health_csv();
//  The quiet line of the programs page; empty: nothing to show.
QString run_health_status(bool& warning);

int run_health_tests(QStringList& report);


}
}
#endif
