#pragma once

// STK Irrlicht CPU mesh ingress. No graphics API or game assets.
#include <S3DVertex.h>
#include "fenix3d.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace stk_fenix {

template<class Vertex, class Index>
bool triangles(const Vertex* vertices, size_t vertex_count,
               const Index* indices, size_t index_count,
               fenix::triangle_face_t* faces, size_t capacity)
{
    static_assert(std::is_base_of_v<irr::video::S3DVertex, Vertex>);
    static_assert(std::is_same_v<Index, irr::u16> || std::is_same_v<Index, irr::u32>);
    if (!vertices || !indices || !faces || index_count % 3 || index_count / 3 > capacity)
        return false;

    const auto point = [](const Vertex& v) {
        return fenix::triangle_point_t{{v.Pos.X, v.Pos.Y, v.Pos.Z},
                                      {v.TCoords.X, v.TCoords.Y}};
    };

    // Validate the entire input before touching caller-owned output.
    for (size_t i = 0; i < index_count; ++i) {
        if (indices[i] >= vertex_count) return false;
        const auto v = point(vertices[indices[i]]);
        if (!std::isfinite(v.pos.x) || !std::isfinite(v.pos.y) || !std::isfinite(v.pos.z) ||
            !std::isfinite(v.tc.u) || !std::isfinite(v.tc.v)) return false;
    }

    for (size_t i = 0; i < index_count; i += 3) {
        const auto a = point(vertices[indices[i]]);
        const auto b = point(vertices[indices[i+1]]);
        const auto c = point(vertices[indices[i+2]]);
        const fenix::vertex_3d_t ab{b.pos.x-a.pos.x,b.pos.y-a.pos.y,b.pos.z-a.pos.z};
        const fenix::vertex_3d_t ac{c.pos.x-a.pos.x,c.pos.y-a.pos.y,c.pos.z-a.pos.z};
        // Both engines use +Y up, +Z forwards. Derive a flat face normal.
        faces[i/3] = {a,b,c,{ab.y*ac.z-ab.z*ac.y,
                             ab.z*ac.x-ab.x*ac.z,
                             ab.x*ac.y-ab.y*ac.x}};
    }
    return true;
}

} // namespace stk_fenix
