diagnostic(off, derivative_uniformity);

struct gl_PerVertex {
  gl_Position : vec4<f32>,
  gl_PointSize : f32,
  gl_ClipDistance : array<f32, 1u>,
  gl_CullDistance : array<f32, 1u>,
}

var<private> v : gl_PerVertex;

struct tint_padded_array_element {
  @size(16u)
  tint_element : vec2<f32>,
}

struct UniformData_1_1 {
  mvp : mat4x4<f32>,
  tex_uv : array<tint_padded_array_element, 4u>,
}

@group(1u) @binding(0u) var<uniform> v_1 : UniformData_1_1;

var<private> out_color : vec4<f32>;

var<private> out_tex_coord : vec2<f32>;

fn main_inner(in_position : vec3<f32>, in_color : vec4<f32>, in_tex_coord : vec2<f32>, in_normal : vec3<f32>) {
  v.gl_Position = (v_1.mvp * vec4<f32>(in_position.x, in_position.y, in_position.z, 1.0f));
  out_color = in_color;
  out_tex_coord = in_tex_coord;
}

struct tint_symbol {
  @builtin(position)
  gl_Position : vec4<f32>,
  @location(1u)
  out_color : vec4<f32>,
  @location(0u)
  out_tex_coord : vec2<f32>,
}

@vertex
fn main(@location(0u) in_position : vec3<f32>, @location(3u) in_color : vec4<f32>, @location(2u) in_tex_coord : vec2<f32>, @location(1u) in_normal : vec3<f32>) -> tint_symbol {
  main_inner(in_position, in_color, in_tex_coord, in_normal);
  return tint_symbol(v.gl_Position, out_color, out_tex_coord);
}

