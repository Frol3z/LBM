#pragma once

    // NOTE: coordinate system is X-right, Y-up
    
    // Velocity directions
    constexpr std::array<Vec2<float>, Q> e = {{
        {0, 0},   // e0 (rest)
        {1, 0},   // e1 (right)
        {0, 1},   // e2 (up)
        {-1, 0},  // e3 (left)
        {0, -1},  // e4 (down)
        {1, 1},   // e5 (up-right)
        {-1, 1},  // e6 (up-left)
        {-1, -1}, // e7 (down-left)
        {1, -1}   // e8 (down-right)
    }};

    // Opposite directions
    constexpr std::array<uint32_t, Q> opposite = {0, 3, 4, 1, 2, 7, 8, 5, 6};

    // Directions weights
    constexpr std::array<float, Q> w = {
        4.0f / 9.0f,  // w0 (rest)
        1.0f / 9.0f,  // w1 (right)
        1.0f / 9.0f,  // w2 (up)
        1.0f / 9.0f,  // w3 (left)
        1.0f / 9.0f,  // w4 (down)
        1.0f / 36.0f, // w5 (up-right)
        1.0f / 36.0f, // w6 (up-left)
        1.0f / 36.0f, // w7 (down-left)
        1.0f / 36.0f, // w8 (down-right)
    };