/*
 * tests_ocr_gui.cpp
 *
 * Tests of the application while it reads the text in images: the reading is background
 * work and must leave the user interface as fluid as without it, on every system.
 *
 * Copyright 2009-2026
 * Giuseppe Penone <giuspen@gmail.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston,
 * MA 02110-1301, USA.
 */

#ifdef HAVE_NCNN

#include "ct_app.h"
#include "ct_image.h"
#include "ct_main_win.h"
#include "ct_misc_utils.h"
#include "ct_ocr.h"
#include "tests_common.h"

#include <algorithm>
#include <functional>
#include <thread>
#include <vector>

#include <glib/gstdio.h>

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/resource.h>
#if defined(__linux__)
#include <malloc.h>
#include <sched.h>
#endif
#endif

namespace {

constexpr int kNodesWithImages{3};
constexpr int kImagesPerNode{16};
constexpr int kImages{kNodesWithImages * kImagesPerNode};

// scripts/ci_report_tests.py shows these lines
void print_measure(const std::string& text)
{
    std::cout << "[ MEASURE  ] " << text << std::endl;
}

double now_ms()
{
    return g_get_monotonic_time() / 1000.0;
}

// Processor time used so far by all the threads of the program
double process_cpu_ms()
{
#if defined(_WIN32)
    FILETIME creation, exit, kernel, user;
    GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user);
    auto f_ms = [](const FILETIME& ft) {
        return ((static_cast<guint64>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime) / 10000.0;
    };
    return f_ms(kernel) + f_ms(user);
#else
    struct rusage usage;
    getrusage(RUSAGE_SELF, &usage);
    auto f_ms = [](const struct timeval& tv) { return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0; };
    return f_ms(usage.ru_utime) + f_ms(usage.ru_stime);
#endif
}

#ifndef __APPLE__ // it has no way to do this
// Leave the user interface and the reading of the images on one processor core, the worst
// case for the user interface
bool share_one_core()
{
#if defined(_WIN32)
    return SetProcessAffinityMask(GetCurrentProcess(), 1);
#else
    // the core that the reading of the images uses
    cpu_set_t cpuset;
    CPU_ZERO(&cpuset);
    CPU_SET(std::thread::hardware_concurrency() - 1, &cpuset);
    return 0 == sched_setaffinity(0, sizeof(cpu_set_t), &cpuset);
#endif
}
#endif

struct Times
{
    std::vector<double> ms;

    double percentile(const double fraction) const
    {
        if (ms.empty()) return 0;
        std::vector<double> sorted{ms};
        std::sort(sorted.begin(), sorted.end());
        return sorted[std::min(sorted.size() - 1, static_cast<size_t>(fraction * sorted.size()))];
    }
    std::string str() const
    {
        return fmt::format("{} times, median {:.1f} ms, 95% {:.1f} ms, 99% {:.1f} ms, longest {:.1f} ms",
                           ms.size(), percentile(0.5), percentile(0.95), percentile(0.99), percentile(1));
    }
};

// A document of a few nodes full of screenshots, none of them read yet
fs::path write_document(const fs::path& dir)
{
    // a page of text as large as a usual screenshot, made of the small test images
    auto rPage = Gdk::Pixbuf::create(Gdk::COLORSPACE_RGB, false, 8, 1200, 800);
    rPage->fill(0xffffffff);
    int y{0};
    for (const char* name : {"ocr_test_hello.png", "ocr_test_invoice.png", "ocr_test_mixed.png", "ocr_test_dark_bg.png", "ocr_test_colored.png"}) {
        auto rPart = Gdk::Pixbuf::create_from_file(Glib::build_filename(UT::unitTestsDataDir, name));
        for (const int x : {0, 600}) {
            rPart->copy_area(0, 0, rPart->get_width(), rPart->get_height(), rPage, x, y);
        }
        y += rPart->get_height();
    }
    gchar* pBuffer{nullptr};
    gsize bufferSize{0};
    rPage->save_to_buffer(pBuffer, bufferSize, "png");
    g_autofree gchar* pBase64 = g_base64_encode(reinterpret_cast<const guchar*>(pBuffer), bufferSize);
    g_free(pBuffer);

    std::string xml{"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<cherrytree>"};
    auto f_node = [&](const int id, const std::string& name, const std::string& content) {
        xml += fmt::format("<node name=\"{}\" unique_id=\"{}\" prog_lang=\"custom-colors\" tags=\"\" readonly=\"0\" "
                           "custom_icon_id=\"0\" is_bold=\"0\" foreground=\"\" ts_creation=\"0\" ts_lastsave=\"0\">{}</node>",
                           name, id, content);
    };
    f_node(1, "typing", "<rich_text>typing\n</rich_text>");
    for (int node = 0; node < kNodesWithImages; ++node) {
        std::string content{"<rich_text>images</rich_text>"};
        for (int image = 0; image < kImagesPerNode; ++image) {
            content += fmt::format("<encoded_png char_offset=\"{}\" justification=\"left\" link=\"\">{}</encoded_png>", 6 + image, pBase64);
        }
        f_node(2 + node, fmt::format("images{}", node), content);
    }
    xml += "</cherrytree>\n";
    const fs::path filepath = dir / "ocr_scan.ctdx";
    g_file_set_contents(filepath.c_str(), xml.c_str(), xml.size(), nullptr);
    return filepath;
}

class TestOcrScanApp : public CtApp
{
public:
    explicit TestOcrScanApp(std::function<void(CtMainWin*)> steps)
     : CtApp{"_test_ocr_scan", Gio::APPLICATION_NON_UNIQUE}
     , _steps{std::move(steps)}
    {
        _no_gui = true;
    }

private:
    void on_activate() final
    {
        _on_startup();
        auto quitGuard = scope_guard([this](void*) { quit(); });
        // a window with its user interface: without it no image is read
        CtMainWin* pWin = _create_window(false/*no_gui*/);
        g_autofree gchar* pDir = g_dir_make_tmp("ct_ocr_XXXXXX", nullptr);
        const fs::path dir{pDir};
        const fs::path document = write_document(dir);
        auto windowGuard = scope_guard([&](void*) {
            pWin->force_exit() = true;
            remove_window(*pWin);
            fs::remove_all(dir);
        });
        pWin->resize(900, 600);
        pWin->show_all();
        ASSERT_TRUE(pWin->file_open(document, "typing"/*node*/, ""/*anchor*/, ""/*password*/));
        ASSERT_TRUE(pWin->curr_tree_iter());
        ASSERT_EQ("typing", pWin->curr_tree_iter().get_node_name());
        _steps(pWin);
    }

    std::function<void(CtMainWin*)> _steps;
};

// Without using the processor while there is nothing to do
void run_events_once()
{
    if (gtk_events_pending()) gtk_main_iteration_do(false);
    else g_usleep(500);
}

void run_events_for(const double ms)
{
    const double end = now_ms() + ms;
    while (now_ms() < end) run_events_once();
}

bool run_events_until(const double timeoutMs, const std::function<bool()>& f_done)
{
    const double end = now_ms() + timeoutMs;
    while (not f_done()) {
        if (now_ms() > end) return false;
        run_events_once();
    }
    return true;
}

void draw_now(CtMainWin* pWin)
{
    while (gtk_events_pending()) gtk_main_iteration_do(false);
    pWin->get_text_view().mm().queue_draw();
    if (auto rWindow = pWin->get_window()) rWindow->process_updates(true/*update_children*/);
}

// How long the user waits for each character typed to be on the screen. A key is pressed every
// 16 ms, also while the user interface is busy: the wait counts from there
void type_for(CtMainWin* pWin, const double ms, Times& times, const std::function<bool()>& f_go_on = []{ return true; })
{
    auto& textView = pWin->get_text_view().mm();
    const double end = now_ms() + ms;
    double keyPress = now_ms();
    int typed{0};
    while (now_ms() < end and f_go_on()) {
        while (now_ms() < keyPress) run_events_once();
        auto rBuffer = textView.get_buffer();
        rBuffer->insert(rBuffer->end(), ++typed % 60 ? "x" : "\n");
        textView.scroll_to(rBuffer->get_insert());
        draw_now(pWin);
        times.ms.push_back(now_ms() - keyPress);
        keyPress = std::max(keyPress + 16, now_ms());
    }
}

// How long the user waits for each node selected to be on the screen
void switch_nodes(CtMainWin* pWin, const int rounds, Times& times)
{
    for (int i = 0; i < rounds * (1 + kNodesWithImages); ++i) {
        CtTreeIter iter = pWin->get_tree_store().get_node_from_node_id(1 + (i + 1) % (1 + kNodesWithImages));
        const double start = now_ms();
        pWin->get_tree_view().set_cursor_safe(static_cast<Gtk::TreeModel::iterator>(iter));
        draw_now(pWin);
        times.ms.push_back(now_ms() - start);
        run_events_for(50);
    }
}

int count_read(CtMainWin* pWin, std::string* pWrongText = nullptr)
{
    int numRead{0};
    for (int node = 0; node < kNodesWithImages; ++node) {
        CtTreeIter iter = pWin->get_tree_store().get_node_from_node_id(2 + node);
        for (auto* pWidget : iter.get_anchored_widgets_fast()) {
            auto* pImage = dynamic_cast<CtImagePng*>(pWidget);
            if (not pImage or pImage->get_ocr_boxes().empty()) continue;
            ++numRead;
            if (pWrongText and std::string::npos == pImage->get_ocr_text().raw().find("12345")) {
                *pWrongText = pImage->get_ocr_text();
            }
        }
    }
    return numRead;
}

// The scan starts 3 s after the document is open
bool wait_scan_start(CtMainWin* pWin)
{
    return run_events_until(60000, [&]{
        auto* pOcr = pWin->get_ocr_manager();
        return pOcr and pOcr->total_enqueued() == static_cast<size_t>(kImages) and pOcr->pending_count() < static_cast<size_t>(kImages);
    });
}

void run_app(std::function<void(CtMainWin*)> steps)
{
    if (not CtOcrManager::is_available()) GTEST_SKIP() << "OCR models not available";
    TestOcrScanApp app{std::move(steps)};
    app.run(0, nullptr);
}

// The longest pause that is not noticed as a stutter
constexpr double kNoticeableMs{100};

void expect_as_fluid(const char* what, const Times& without, const Times& during)
{
    print_measure(fmt::format("{} without a scan: {}", what, without.str()));
    print_measure(fmt::format("{} during a scan: {}", what, during.str()));
    // one more frame at 60 per second, at most, on machines where drawing is slow already
    EXPECT_LE(during.percentile(0.5), without.percentile(0.5) + 8);
    EXPECT_LE(during.percentile(0.95), without.percentile(0.95) + 16);
    EXPECT_LE(during.percentile(0.99), std::max(kNoticeableMs, without.percentile(0.99) + 16));
}

} // namespace

TEST(OcrScanGui, TypingIsAsFluidDuringAScan)
{
    run_app([](CtMainWin* pWin) {
        Times without, during;
        type_for(pWin, 2000, without);
        ASSERT_TRUE(wait_scan_start(pWin));
        type_for(pWin, 6000, during, [&]{ return pWin->get_ocr_manager()->pending_count() > 0; });
        ASSERT_GT(during.ms.size(), 50u);
        expect_as_fluid("typing", without, during);
    });
}

TEST(OcrScanGui, SwitchingNodesIsAsFluidDuringAScan)
{
    run_app([](CtMainWin* pWin) {
        Times first, without, during;
        switch_nodes(pWin, 1, first); // loads the nodes
        switch_nodes(pWin, 3, without);
        ASSERT_EQ(0u, pWin->get_ocr_manager()->total_enqueued()) << "the scan started too early to compare";
        ASSERT_TRUE(wait_scan_start(pWin));
        switch_nodes(pWin, 6, during);
        ASSERT_GT(pWin->get_ocr_manager()->pending_count(), 0u) << "the scan ended too early to compare";
        expect_as_fluid("switching nodes", without, during);
    });
}

TEST(OcrScanGui, ScanUsesOneCoreAndReadsAllImages)
{
    run_app([](CtMainWin* pWin) {
        ASSERT_TRUE(wait_scan_start(pWin));
        const double cpuStart = process_cpu_ms();
        const double start = now_ms();
        const size_t pendingStart = pWin->get_ocr_manager()->pending_count();
        ASSERT_TRUE(run_events_until(120000, [&]{ return pWin->get_ocr_manager()->pending_count() == 0; }));
        const double elapsed = now_ms() - start;
        const double cpu = process_cpu_ms() - cpuStart;
        print_measure(fmt::format("{} images, {:.0f} ms each, {:.2f} cores used", pendingStart, elapsed / pendingStart, cpu / elapsed));
        // the rest is the user interface, which shows the progress
        EXPECT_LE(cpu / elapsed, 1.25);

        std::string wrongText;
        EXPECT_TRUE(run_events_until(10000, [&]{ return count_read(pWin) == kImages; })) << count_read(pWin) << " of " << kImages;
        count_read(pWin, &wrongText);
        EXPECT_EQ("", wrongText);
        EXPECT_NE(std::string::npos, pWin->get_status_bar().ocrLabel.get_text().raw().find(fmt::format("{0}/{0}", kImages)));
    });
}

TEST(OcrScanGui, ModelsInAFolderWithLettersOfOtherLanguages)
{
    run_app([](CtMainWin* pWin) {
        g_autofree gchar* pDir = g_dir_make_tmp("ct_модели_é_XXXXXX", nullptr);
        ASSERT_TRUE(pDir);
        const fs::path modelDir{pDir};
        auto dirGuard = scope_guard([&](void*) { fs::remove_all(modelDir); });
        const fs::path sourceDir = fs::get_cherrytree_datadir() / "data" / "ocr_models";
        for (const char* name : {"PP_LCNet_x0_25_textline_ori.bin", "PP_LCNet_x0_25_textline_ori.param",
                                 "PP_OCRv6_tiny_det.bin", "PP_OCRv6_tiny_det.param",
                                 "PP_OCRv6_tiny_rec.bin", "PP_OCRv6_tiny_rec.param", "ppocr_keys_v6_tiny.txt"}) {
            ASSERT_TRUE(fs::copy_file(sourceDir / name, modelDir / name)) << name;
        }
        CtImagePng* pImage{nullptr};
        for (auto* pWidget : pWin->get_tree_store().get_node_from_node_id(2).get_anchored_widgets_fast()) {
            pImage = dynamic_cast<CtImagePng*>(pWidget);
            if (pImage) break;
        }
        ASSERT_TRUE(pImage);
        CtOcrManager ocrManager{modelDir.string()};
        ASSERT_TRUE(ocrManager.enqueue(pImage->get_raw_blob(), 2, pImage));
        ASSERT_TRUE(run_events_until(30000, [&]{ return not ocrManager.resultQueue.empty(); }));
        const std::string text = ocrManager.resultQueue.pop_front().ocrText;
        EXPECT_NE(std::string::npos, text.find("12345")) << "got: " << text;
    });
}

TEST(OcrScanGui, ClosingBeforeTheScanStarts)
{
#if defined(__GLIBC__)
    // overwrite the memory that is freed, so that using a closed window does not work by luck
    mallopt(M_PERTURB, 165);
    auto perturbGuard = scope_guard([](void*) { mallopt(M_PERTURB, 0); });
#endif
    run_app([](CtMainWin*) {});
    if (::testing::Test::IsSkipped()) return;
    // the time when the scan of the closed window would have started
    run_events_for(3500);
}

TEST(OcrScanGui, ClosingDuringAScanIsQuick)
{
    double closeStart{0};
    run_app([&](CtMainWin* pWin) {
        ASSERT_TRUE(wait_scan_start(pWin));
        ASSERT_GT(pWin->get_ocr_manager()->pending_count(), 10u);
        closeStart = now_ms();
    });
    if (::testing::Test::IsSkipped()) return;
    // only the image being read is waited for
    const double closeMs = now_ms() - closeStart;
    print_measure(fmt::format("closed in {:.0f} ms", closeMs));
    EXPECT_LT(closeMs, 3000);
}

#ifndef __APPLE__
TEST(OcrScanGui, TypingComesFirstOnASharedCore)
{
    // in a process of its own: the limit to one core stays until its end
    ::testing::FLAGS_gtest_death_test_style = "threadsafe";
    EXPECT_EXIT({
        run_app([](CtMainWin* pWin) {
            Times without, during;
            ASSERT_TRUE(share_one_core());
            type_for(pWin, 2000, without);
            ASSERT_TRUE(wait_scan_start(pWin));
            type_for(pWin, 6000, during, [&]{ return pWin->get_ocr_manager()->pending_count() > 0; });
            ASSERT_GT(during.ms.size(), 50u);
            expect_as_fluid("typing", without, during);
        });
        std::exit(::testing::Test::HasFailure() ? 1 : 0);
    }, ::testing::ExitedWithCode(0), "");
}
#endif

#endif // HAVE_NCNN
