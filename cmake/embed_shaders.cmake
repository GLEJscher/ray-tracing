# shaders/ 폴더의 파일을 C++ 문자열로 바꿔 실행 파일 하나에 담습니다.
set(out "#pragma once\n")
foreach(name common.glsl scene.glsl haze.glsl materials.glsl trace.frag accumulate.frag denoise.frag composite.frag
             resolve.frag bloom.frag present.frag)
  file(READ "${SHADER_DIR}/${name}" text)
  string(REPLACE "." "_" id "${name}")
  string(APPEND out "static const char SHADER_${id}[] = R\"GLSL(${text})GLSL\";\n")
endforeach()
file(WRITE "${OUTPUT}" "${out}")
