//+----------------------------------------------------------------------------+
//| Description:  Magic Set Editor - Program to make card games                |
//| Copyright:    (C) Twan van Laarhoven and the other MSE developers          |
//| License:      GNU General Public License 2 or later (see file COPYING)     |
//+----------------------------------------------------------------------------+

#pragma once

// ----------------------------------------------------------------------------- : Includes

#include <util/prec.hpp>
#include <gfx/gfx.hpp>
#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <thread>

// ----------------------------------------------------------------------------- : ImageSaver

/// Write an image to a file, throws an error if that fails
void save_image(const Image& img, const String& filename);

/// Writes images to files in the background, because compressing them takes longer than drawing them
class ImageSaver {
public:
  ImageSaver();
  /// Waits for all images, but doesn't report errors
  ~ImageSaver();
  ImageSaver(const ImageSaver&) = delete;
  ImageSaver& operator=(const ImageSaver&) = delete;

  /// Write an image, waits when there are already many images to do.
  /** There can be no other references to the data of the image, because wxImage doesn't count those in a thread safe way.
   *  Throws an error if one of the earlier images could not be written.
   */
  void save(Image&& img, const String& filename);
  /// Wait until all images are written. Throws an error if that failed
  void finish();

private:
  struct Job {
    Image image;
    String filename;
  };
  std::mutex mutex;
  std::condition_variable job_added, job_done;
  std::deque<Job> jobs;     ///< Images that no thread is working on yet
  size_t unfinished = 0;    ///< Number of images that are not written yet
  bool stop = false;        ///< Should the threads stop when there are no more jobs?
  std::exception_ptr error; ///< The first problem
  size_t max_threads;
  vector<std::thread> threads;

  void work();
  void throwError();
};
