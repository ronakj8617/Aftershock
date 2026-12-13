#include "aftershock/backend/io_uring_backend.hpp"

#if defined(AFTERSHOCK_HAS_IO_URING)

#include <liburing.h>

#include <stdexcept>

namespace aftershock {

struct IoUringBackend::Impl {
  io_uring ring{};
  bool initialized = false;
};

IoUringBackend::IoUringBackend() : impl_(std::make_unique<Impl>()) {
  if (io_uring_queue_init(256, &impl_->ring, 0) < 0) {
    throw std::runtime_error("io_uring_queue_init failed");
  }
  impl_->initialized = true;
}

IoUringBackend::~IoUringBackend() {
  if (impl_ != nullptr && impl_->initialized) {
    io_uring_queue_exit(&impl_->ring);
  }
}

void IoUringBackend::submit(Operation& op, CompletionSink& /*sink*/) {
  io_uring_sqe* sqe = io_uring_get_sqe(&impl_->ring);
  if (sqe == nullptr) {
    io_uring_submit(&impl_->ring);
    sqe = io_uring_get_sqe(&impl_->ring);
  }
  if (sqe == nullptr) {
    throw std::runtime_error("io_uring_get_sqe failed");
  }
  // Placeholder submission. A real integration supplies a valid fd, buffer and
  // length; the invalid descriptor here still exercises the completion path.
  io_uring_prep_read(sqe, -1, nullptr, 0, 0);
  io_uring_sqe_set_data64(sqe, op.id());
  io_uring_submit(&impl_->ring);
}

void IoUringBackend::request_cancel(Operation& op, CompletionSink& /*sink*/) {
  io_uring_sqe* sqe = io_uring_get_sqe(&impl_->ring);
  if (sqe == nullptr) {
    return;
  }
  io_uring_prep_cancel64(sqe, op.id(), 0);
  io_uring_sqe_set_data64(sqe, op.id());
  io_uring_submit(&impl_->ring);
}

void IoUringBackend::retire(Operation& /*op*/) {}

void IoUringBackend::shutdown() {}

int IoUringBackend::poll(CompletionSink& sink, int wait_nr) {
  if (wait_nr > 0) {
    io_uring_submit_and_wait(&impl_->ring, wait_nr);
  }
  int processed = 0;
  io_uring_cqe* cqe = nullptr;
  unsigned head = 0;
  io_uring_for_each_cqe(&impl_->ring, head, cqe) {
    const OperationId id = io_uring_cqe_get_data64(cqe);
    CompletionInfo info;
    info.result = cqe->res;
    info.failed = cqe->res < 0;
    sink.on_completion(id, info);
    ++processed;
  }
  io_uring_cq_advance(&impl_->ring, static_cast<unsigned>(processed));
  return processed;
}

}  // namespace aftershock

#endif  // AFTERSHOCK_HAS_IO_URING
