#include "p2_soft_gpu.hpp"

#include <cstdint>
#include <cstdio>

namespace {
constexpr std::uint32_t kFramebuffer = psprecomp::GuestMemory::kPhysicalBase;
constexpr std::uint32_t kTexture = kFramebuffer + 0x00100000u;
constexpr std::uint32_t kClut = kFramebuffer + 0x00110000u;
constexpr std::uint32_t kBackground = 0xFF102030u;

bool expect_pixel(const psprecomp::GuestMemory &memory, std::uint32_t x, std::uint32_t y,
    std::uint32_t expected) {
    const std::uint32_t actual = memory.load32(kFramebuffer + (y * 512u + x) * 4u);
    if (actual == expected) return true;
    std::printf("FAIL: pixel (%u,%u) = 0x%08X, expected 0x%08X\n", x, y, actual, expected);
    return false;
}
} // namespace

int main() {
    psprecomp::GuestMemory memory(4u * 1024u * 1024u);
    p2_psp::SoftwareGpu gpu;

    for (std::uint32_t y = 0; y < p2_psp::kPspHeight; ++y) {
        for (std::uint32_t x = 0; x < p2_psp::kPspWidth; ++x) {
            memory.store32(kFramebuffer + (y * 512u + x) * 4u, kBackground);
        }
    }

    // A 2x2 CLUT8 glyph: opaque white, transparent, half-alpha white, opaque black.
    memory.store8(kTexture + 0u, 1u);
    memory.store8(kTexture + 1u, 2u);
    memory.store8(kTexture + 2u, 3u);
    memory.store8(kTexture + 3u, 4u);
    memory.store32(kClut + 1u * 4u, 0xFFFFFFFFu);
    memory.store32(kClut + 2u * 4u, 0x00FFFFFFu);
    memory.store32(kClut + 3u * 4u, 0x80FFFFFFu);
    memory.store32(kClut + 4u * 4u, 0xFF000000u);

    p2_psp::gpu::DrawCall call;
    call.primitive = p2_psp::gpu::PrimitiveType::Sprites;
    call.through = true;
    call.target = {.color_address = kFramebuffer, .color_stride = 512u, .color_format = 3u};
    call.texture = {
        .enabled = true,
        .address = kTexture,
        .buffer_width = 2u,
        .width = 2u,
        .height = 2u,
        .format = p2_psp::gpu::TextureFormat::Clut8,
        .clut_address = kClut,
        .clut_format = 3u,
        .clut_mask = 0xFFu,
        .function = 0u,
        .alpha_from_texture = true,
        .wrap_s = 1u,
        .wrap_t = 1u,
    };
    call.blend = {.enabled = true, .source_factor = 2u, .destination_factor = 3u, .equation = 0u};

    p2_psp::gpu::Vertex top_left;
    top_left.position = {10.0f, 20.0f, 0.0f, 1.0f};
    top_left.texcoord = {0.0f, 0.0f};
    p2_psp::gpu::Vertex bottom_right;
    bottom_right.position = {12.0f, 22.0f, 0.0f, 1.0f};
    bottom_right.texcoord = {2.0f, 2.0f};
    call.vertices = {top_left, bottom_right};

    gpu.apply_draw(memory, call);

    bool passed = true;
    passed &= expect_pixel(memory, 10u, 20u, 0xFFFFFFFFu);
    passed &= expect_pixel(memory, 11u, 20u, kBackground);
    passed &= expect_pixel(memory, 10u, 21u, 0xFF889098u);
    passed &= expect_pixel(memory, 11u, 21u, 0xFF000000u);
    passed &= expect_pixel(memory, 12u, 20u, kBackground);
    if (passed) std::puts("PASS");
    return passed ? 0 : 1;
}
