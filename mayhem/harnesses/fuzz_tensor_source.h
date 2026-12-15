// Shared by the weight-container harnesses: list the tensors of an opened TensorSource and read
// (raw bytes and converted to f32) the first few of them.
#pragma once
#include "engine/framework/assets/tensor_source.h"
#include <exception>
#include <memory>

inline void exercise_tensor_source(const std::shared_ptr<const engine::assets::TensorSource> & source) {
    if (!source) return;
    const auto tensors = source->tensors();
    size_t n = 0;
    for (const auto & meta : tensors) {
        if (++n > 16) break;
        (void) source->has_tensor(meta.name);
        try { (void) source->require_metadata(meta.name); } catch (const std::exception &) {}
        try { (void) source->require_tensor_data(meta.name); } catch (const std::exception &) {}
        try { (void) source->require_f32(meta.name); } catch (const std::exception &) {}
    }
}
