diagnostic(off, derivative_uniformity);

struct gl_PerVertex {
  gl_Position : vec4<f32>,
  gl_PointSize : f32,
  gl_ClipDistance : array<f32, 1u>,
  gl_CullDistance : array<f32, 1u>,
}

var<private> v : gl_PerVertex;

struct UniformData_1 {
  mvp : mat4x4<f32>,
}

@group(1u) @binding(0u) var<uniform> v_1 : UniformData_1;

var<private> out_color : vec4<f32>;

var<private> out_uv : vec2<f32>;

fn main_inner(in_position : vec2<f32>, in_color : vec4<f32>, in_uv : vec2<f32>) {
  v.gl_Position = (v_1.mvp * vec4<f32>(in_position.x, in_position.y, 0.0f, 1.0f));
  out_color = in_color;
  out_uv = in_uv;
}

struct tint_symbol {
  @builtin(position)
  gl_Position : vec4<f32>,
  @location(1u)
  out_color : vec4<f32>,
  @location(0u)
  out_uv : vec2<f32>,
}

@vertex
fn main(@location(0u) in_position : vec2<f32>, @location(2u) in_color : vec4<f32>, @location(1u) in_uv : vec2<f32>) -> tint_symbol {
  main_inner(in_position, in_color, in_uv);
  return tint_symbol(v.gl_Position, out_color, out_uv);
}

