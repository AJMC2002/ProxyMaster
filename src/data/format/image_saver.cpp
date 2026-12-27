//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <util/error.hpp>
#include <util/file_utils.hpp>
#include <data/format/image_saver.hpp>

const size_t MAX_THREADS = 8; // more doesn't help, drawing the images is slower then. And images can use a lot of memory

// ----------------------------------------------------------------------------- : ImageSaver

void save_image(const Image& img, const String& filename) {
  if (!retry_io([&] { return img.SaveFile(filename); })) {
    throw Error(_("Unable to write image file '") + filename + _("'"));
  }
}

ImageSaver::ImageSaver()
  : max_threads(min(MAX_THREADS, max(size_t(1), size_t(std::thread::hardware_concurrency())))) {}

ImageSaver::~ImageSaver() {
  {
    std::lock_guard<std::mutex> lock(mutex);
    stop = true;
  }
  job_added.notify_all();
  for (auto& thread : threads) thread.join();
}

void ImageSaver::save(Image&& img, const String& filename) {
  std::unique_lock<std::mutex> lock(mutex);
  job_done.wait(lock, [this] { return unfinished < 2 * max_threads; });
  throwError();
  // Strings are copied by character, some implementations share the data between copies
  jobs.push_back({Image(), String(filename.wc_str())});
  jobs.back().image = img;
  img = Image(); // now the job has the only reference
  ++unfinished;
  if (threads.size() < min(unfinished, max_threads)) threads.emplace_back(&ImageSaver::work, this);
  job_added.notify_one();
}

void ImageSaver::finish() {
  std::unique_lock<std::mutex> lock(mutex);
  job_done.wait(lock, [this] { return unfinished == 0; });
  throwError();
}

void ImageSaver::throwError() {
  if (error) std::rethrow_exception(std::exchange(error, nullptr));
}

void ImageSaver::work() {
  std::unique_lock<std::mutex> lock(mutex);
  while (true) {
    job_added.wait(lock, [this] { return stop || !jobs.empty(); });
    if (jobs.empty()) return;
    {
      Job job = jobs.front();
      jobs.pop_front(); // while locked, so this is the only reference again
      lock.unlock();
      std::exception_ptr problem;
      try {
        save_image(job.image, job.filename);
      } catch (...) {
        problem = std::current_exception();
      }
      job.image = Image();
      lock.lock();
      if (problem && !error) error = problem;
    }
    --unfinished;
    job_done.notify_all();
  }
}
