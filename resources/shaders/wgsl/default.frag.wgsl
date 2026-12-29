diagnostic(off, derivative_uniformity);

var<private> out_color : vec4<f32>;

@group(2u) @binding(1u) var tex_sampler_sampler : sampler;

@group(2u) @binding(0u) var tex_sampler_image : texture_2d<f32>;

fn main_inner(in_tex_coord : vec2<f32>, in_color : vec4<f32>) {
  out_color = (textureSample(tex_sampler_image, tex_sampler_sampler, in_tex_coord) * in_color);
}

@fragment
fn main(@location(0u) in_tex_coord : vec2<f32>, @location(1u) in_color : vec4<f32>) -> @location(0u) vec4<f32> {
  main_inner(in_tex_coord, in_color);
  return out_color;
}

