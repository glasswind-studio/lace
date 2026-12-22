struct Globals {
    viewport: vec2<f32>,
    dpi_scale: f32,
    _pad: f32,
};

struct QuadInstance {
    pos: vec2<f32>,
    size: vec2<f32>,
    corner_radii: vec4<f32>,
    fill_color: vec4<f32>,
    border_color: vec4<f32>,
    border_width: f32,
    shadow_blur: f32,
    shadow_offset: vec2<f32>,
    clip_rect: vec4<f32>,
    ring_color: vec4<f32>,
    ring_width: f32,
    ring_offset: f32,
    backdrop_alpha: f32,
    backdrop_radius: f32,
};

struct GlyphInstance {
    pos: vec2<f32>,
    size: vec2<f32>,
    uv_min: vec2<f32>,
    uv_max: vec2<f32>,
    color: vec4<f32>,
    clip_rect: vec4<f32>,
};

struct ImageInstance {
    pos: vec2<f32>,
    size: vec2<f32>,
    uv_min: vec2<f32>,
    uv_max: vec2<f32>,
    corner_radii: vec4<f32>,
    tint: vec4<f32>,
    clip_rect: vec4<f32>,
};

struct BlurParams {
    dir: vec2<f32>,
    _pad: vec2<f32>,
};

@group(0) @binding(0) var<uniform> g: Globals;
@group(0) @binding(1) var<storage, read> quads: array<QuadInstance>;

@group(1) @binding(0) var<storage, read> glyphs: array<GlyphInstance>;
@group(1) @binding(1) var atlas_tex: texture_2d<f32>;
@group(1) @binding(2) var atlas_sampler: sampler;

@group(2) @binding(0) var<storage, read> images: array<ImageInstance>;
@group(2) @binding(1) var image_tex: texture_2d<f32>;
@group(2) @binding(2) var image_sampler: sampler;

@group(3) @binding(0) var<uniform> blur_params: BlurParams;
@group(3) @binding(1) var post_tex: texture_2d<f32>;
@group(3) @binding(2) var post_sampler: sampler;

fn to_ndc(wp: vec2<f32>) -> vec2<f32> {
    return vec2<f32>(
        (wp.x / g.viewport.x) * 2.0 - 1.0,
        1.0 - (wp.y / g.viewport.y) * 2.0
    );
}

fn clip_coverage(wp: vec2<f32>, clip_rect: vec4<f32>, aa: f32) -> f32 {
    if (clip_rect.z > 0.0 && clip_rect.w > 0.0) {
        let ch = clip_rect.zw * 0.5;
        let cp = wp - (clip_rect.xy + ch);
        let cd = max(abs(cp.x) - ch.x, abs(cp.y) - ch.y);
        return smoothstep(aa, -aa, cd);
    }
    return 1.0;
}

fn sd_rounded_box(p: vec2<f32>, half_size: vec2<f32>, radii: vec4<f32>) -> f32 {
    let top_r = select(radii.y, radii.x, p.x < 0.0);
    let bot_r = select(radii.z, radii.w, p.x < 0.0);
    let r = min(select(bot_r, top_r, p.y < 0.0), min(half_size.x, half_size.y));
    let d = abs(p) - half_size + vec2<f32>(r);
    return min(max(d.x, d.y), 0.0) + length(max(d, vec2<f32>(0.0))) - r;
}

fn composite_ring_and_shadow(
    q: QuadInstance,
    p: vec2<f32>,
    half_size: vec2<f32>,
    d_outer: f32,
    aa: f32,
    box_pm: vec4<f32>
) -> vec4<f32> {
    var out_pm = box_pm;
    if (q.shadow_blur > 0.0) {
        let d_shadow = sd_rounded_box(p - q.shadow_offset, half_size, q.corner_radii);
        let s_cov = smoothstep(q.shadow_blur, -q.shadow_blur * 0.5, d_shadow);
        let s_a = s_cov * s_cov * 0.14 * max(q.fill_color.a, q.backdrop_alpha);
        let shadow_pm = vec4<f32>(0.0, 0.0, 0.0, s_a);
        out_pm = box_pm + shadow_pm * (1.0 - box_pm.a);
    }
    if (q.ring_width > 0.0 && q.ring_color.a > 0.001) {
        let inner_edge = smoothstep(q.ring_offset - aa, q.ring_offset + aa, d_outer);
        let outer_edge = smoothstep(q.ring_offset + q.ring_width + aa, q.ring_offset + q.ring_width - aa, d_outer);
        let ring_a = q.ring_color.a * inner_edge * outer_edge;
        let ring_pm = vec4<f32>(q.ring_color.rgb * ring_a, ring_a);
        out_pm = ring_pm + out_pm * (1.0 - ring_pm.a);
    }
    return out_pm;
}

struct VsOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) world_pos: vec2<f32>,
    @location(1) @interpolate(flat) idx: u32,
};

@vertex
fn vs_main(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> VsOut {
    let q = quads[iid];
    let uv = vec2<f32>(f32(vid & 1u), f32((vid >> 1u) & 1u));

    let shadow_pad = q.shadow_blur * 2.0 + max(abs(q.shadow_offset.x), abs(q.shadow_offset.y)) + 2.0;
    let ring_pad = select(0.0, q.ring_width + q.ring_offset + 2.0, q.ring_width > 0.0);
    let pad = max(shadow_pad, ring_pad);
    let p0 = q.pos - vec2<f32>(pad);
    let p1 = q.pos + q.size + vec2<f32>(pad);
    let wp = mix(p0, p1, uv);

    var out: VsOut;
    out.clip_pos = vec4<f32>(to_ndc(wp), 0.0, 1.0);
    out.world_pos = wp;
    out.idx = iid;
    return out;
}

@fragment
fn fs_main(in: VsOut) -> @location(0) vec4<f32> {
    let q = quads[in.idx];
    let aa = 0.5 / max(g.dpi_scale, 1.0);
    let clip_alpha = clip_coverage(in.world_pos, q.clip_rect, aa);
    if (clip_alpha <= 0.001) {
        discard;
    }

    let half_size = q.size * 0.5;
    let p = in.world_pos - (q.pos + half_size);
    let d_outer = sd_rounded_box(p, half_size, q.corner_radii);
    let outer_cov = smoothstep(aa, -aa, d_outer);

    var box_rgba = q.fill_color;
    if (q.border_width > 0.0) {
        let d_inner = d_outer + q.border_width;
        let border_t = smoothstep(-aa, aa, d_inner);
        box_rgba = mix(q.fill_color, q.border_color, border_t);
    }
    let box_a = box_rgba.a * outer_cov;
    let box_pm = vec4<f32>(box_rgba.rgb * box_a, box_a);

    var out_pm = composite_ring_and_shadow(q, p, half_size, d_outer, aa, box_pm);
    out_pm *= clip_alpha;
    if (out_pm.a <= 0.001) {
        discard;
    }
    return out_pm;
}

@fragment
fn fs_blur_quad(in: VsOut) -> @location(0) vec4<f32> {
    let q = quads[in.idx];
    let aa = 0.5 / max(g.dpi_scale, 1.0);
    let clip_alpha = clip_coverage(in.world_pos, q.clip_rect, aa);
    if (clip_alpha <= 0.001) {
        discard;
    }

    let half_size = q.size * 0.5;
    let p = in.world_pos - (q.pos + half_size);
    let d_outer = sd_rounded_box(p, half_size, q.corner_radii);
    let outer_cov = smoothstep(aa, -aa, d_outer);

    let bg_uv = clamp(in.world_pos / g.viewport, vec2<f32>(0.0), vec2<f32>(1.0));
    let blurred = textureSample(post_tex, post_sampler, bg_uv);
    let glass_a = clamp(q.backdrop_alpha, 0.0, 1.0);
    let tint_a = clamp(q.fill_color.a / max(glass_a, 0.0001), 0.0, 1.0);
    var surface_rgb = mix(blurred.rgb, q.fill_color.rgb, tint_a);
    var surface_a = glass_a;

    if (q.border_width > 0.0) {
        let d_inner = d_outer + q.border_width;
        let border_t = smoothstep(-aa, aa, d_inner);
        let border_a = clamp(q.border_color.a / max(glass_a, 0.0001), 0.0, 1.0);
        surface_rgb = mix(surface_rgb, q.border_color.rgb, border_t * border_a);
    }

    let box_a = surface_a * outer_cov;
    let box_pm = vec4<f32>(surface_rgb * box_a, box_a);

    var out_pm = composite_ring_and_shadow(q, p, half_size, d_outer, aa, box_pm);
    out_pm *= clip_alpha;
    if (out_pm.a <= 0.001) {
        discard;
    }
    return out_pm;
}

struct GlyphVsOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) world_pos: vec2<f32>,
    @location(1) uv: vec2<f32>,
    @location(2) @interpolate(flat) idx: u32,
};

@vertex
fn vs_glyph(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> GlyphVsOut {
    let gl = glyphs[iid];
    let t = vec2<f32>(f32(vid & 1u), f32((vid >> 1u) & 1u));
    let wp = gl.pos + gl.size * t;

    var out: GlyphVsOut;
    out.clip_pos = vec4<f32>(to_ndc(wp), 0.0, 1.0);
    out.world_pos = wp;
    out.uv = mix(gl.uv_min, gl.uv_max, t);
    out.idx = iid;
    return out;
}

@fragment
fn fs_glyph(in: GlyphVsOut) -> @location(0) vec4<f32> {
    let gl = glyphs[in.idx];
    let aa = 0.5 / max(g.dpi_scale, 1.0);
    let clip_alpha = clip_coverage(in.world_pos, gl.clip_rect, aa);
    let raw_cov = textureSample(atlas_tex, atlas_sampler, in.uv).r;
    if (raw_cov <= 0.001) {
        discard;
    }

    let lum = dot(gl.color.rgb, vec3<f32>(0.2126, 0.7152, 0.0722));
    let light_t = smoothstep(0.2, 0.8, lum);
    let gamma_exp = mix(1.0 / 1.15, 1.0 / 1.38, light_t);
    let gain = mix(1.08, 1.04, light_t);
    let cov = clamp(pow(raw_cov, gamma_exp) * gain, 0.0, 1.0);

    let a = gl.color.a * cov * clip_alpha;
    if (a <= 0.001) {
        discard;
    }
    return vec4<f32>(gl.color.rgb * a, a);
}

struct ImageVsOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) world_pos: vec2<f32>,
    @location(1) uv: vec2<f32>,
    @location(2) @interpolate(flat) idx: u32,
};

@vertex
fn vs_image(@builtin(vertex_index) vid: u32, @builtin(instance_index) iid: u32) -> ImageVsOut {
    let img = images[iid];
    let t = vec2<f32>(f32(vid & 1u), f32((vid >> 1u) & 1u));
    let wp = img.pos + img.size * t;

    var out: ImageVsOut;
    out.clip_pos = vec4<f32>(to_ndc(wp), 0.0, 1.0);
    out.world_pos = wp;
    out.uv = mix(img.uv_min, img.uv_max, t);
    out.idx = iid;
    return out;
}

@fragment
fn fs_image(in: ImageVsOut) -> @location(0) vec4<f32> {
    let img = images[in.idx];
    let aa = 0.5 / max(g.dpi_scale, 1.0);
    let clip_alpha = clip_coverage(in.world_pos, img.clip_rect, aa);
    let half_size = img.size * 0.5;
    let p = in.world_pos - (img.pos + half_size);
    let d_outer = sd_rounded_box(p, half_size, img.corner_radii);
    let outer_cov = smoothstep(aa, -aa, d_outer);

    let texel = textureSample(image_tex, image_sampler, in.uv) * img.tint;
    let a = texel.a * outer_cov * clip_alpha;
    if (a <= 0.001) {
        discard;
    }
    return vec4<f32>(texel.rgb * a, a);
}

struct PostVsOut {
    @builtin(position) clip_pos: vec4<f32>,
    @location(0) uv: vec2<f32>,
};

@vertex
fn vs_fullscreen(@builtin(vertex_index) vid: u32) -> PostVsOut {
    let uv = vec2<f32>(f32(vid & 1u), f32((vid >> 1u) & 1u));
    var out: PostVsOut;
    out.clip_pos = vec4<f32>(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    out.uv = uv;
    return out;
}

@fragment
fn fs_blur_step(in: PostVsOut) -> @location(0) vec4<f32> {
    let d1 = blur_params.dir * 1.38461538;
    let d2 = blur_params.dir * 3.23076923;
    var sum = textureSample(post_tex, post_sampler, in.uv) * 0.22702703;
    sum += textureSample(post_tex, post_sampler, clamp(in.uv + d1, vec2<f32>(0.0), vec2<f32>(1.0))) * 0.31621622;
    sum += textureSample(post_tex, post_sampler, clamp(in.uv - d1, vec2<f32>(0.0), vec2<f32>(1.0))) * 0.31621622;
    sum += textureSample(post_tex, post_sampler, clamp(in.uv + d2, vec2<f32>(0.0), vec2<f32>(1.0))) * 0.07027027;
    sum += textureSample(post_tex, post_sampler, clamp(in.uv - d2, vec2<f32>(0.0), vec2<f32>(1.0))) * 0.07027027;
    return vec4<f32>(sum.rgb, 1.0);
}

@fragment
fn fs_blit(in: PostVsOut) -> @location(0) vec4<f32> {
    return textureSample(post_tex, post_sampler, in.uv);
}
