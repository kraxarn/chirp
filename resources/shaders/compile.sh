#!/bin/bash

names=("default" "nkui")
formats=("msl" "dxil")

for name in "${names[@]}"
do
	echo "spv/$name.frag.spv"
	glslang -V -o "spv/$name.frag.spv" "glsl/$name.frag" || exit 1

	echo "spv/$name.vert.spv"
	glslang -V -o "spv/$name.vert.spv" "glsl/$name.vert" || exit 1
done

# https://github.com/libsdl-org/SDL_shadercross/issues/232
for name in "${names[@]}"
do
	echo "wgsl/$name.frag.wgsl"
	spv2wgsl < "spv/$name.frag.spv" > "wgsl/$name.frag.wgsl" || exit 1

	echo "wgsl/$name.vert.wgsl"
	spv2wgsl < "spv/$name.vert.spv" > "wgsl/$name.vert.wgsl" || exit 1
done

for name in "${names[@]}"
do
	for format in "${formats[@]}"
	do
		echo "$format/$name.frag.$format"
		shadercross "spv/$name.frag.spv" -o "$format/$name.frag.$format" || exit 1

		echo "$format/$name.vert.$format"
		shadercross "spv/$name.vert.spv" -o "$format/$name.vert.$format" || exit 1
	done
done
