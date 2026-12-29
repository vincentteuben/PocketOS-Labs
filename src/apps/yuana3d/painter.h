//
//  PocketOS Labs - YUANA 3D - triangles for FENIX
//
//  Rule V4 of doc/YUANA3D-CONTRACT.md. FENIX fills the triangles; this part
//  turns and projects them first, with less work than one triangle at a time:
//  a corner that triangles share is calculated once, and a triangle that faces
//  away, lies outside the picture or covers no pixel is dropped at once.
//  The calculations are those of FENIX in the same order, so that every pixel
//  stays the same.
//

#pragma once

// Includes
#include "shapes.h"
#include <vector>

namespace yuana3d {

class Painter {
public:
    // The colours are a table of TABLE_W wide and HAZE high.
    void begin( const fenix::surface_t& surface, const fenix::camera_t& camera, const fenix::config_t& config, const uint16_t* colours, std::vector<float>& depth );
    // Lit from aside, or all as bright; with or without looking at what lies before it.
    void put( const Mesh& mesh, const fenix::transformation_t& at, int haze, bool lit, bool deep );
    // What is still waiting goes to the picture.
    void flush();

    bool plain = false; // FENIX does everything, to compare.

private:
    struct Corner { fenix::vertex_3d_t world, seen; float x = 0, y = 0; uint32_t placed = 0, looked = 0; };
    void alone( const fenix::triangle_face_t* faces, size_t count, const fenix::transformation_t& at, int haze );

    fenix::surface_t surface_{};
    fenix::camera_t camera_;
    fenix::config_t config_;
    const uint16_t* colours_ = nullptr;
    std::vector<float>* depth_ = nullptr;
    fenix::vertex_3d_t light_{};
    float focal_ = 0, ambient_ = 0;
    bool deep_ = true;
    std::vector<fenix::prepared_face_t> waiting_;
    size_t count_ = 0;
    std::vector<Corner> corners_;
    uint32_t stamp_ = 0;
};

} // namespace yuana3d
