# Convierte un archivo de texto en un header C++ con una constante.
# cmake -DINPUT=archivo -DOUTPUT=header.h -DNAME=kNombre -P embed.cmake
file(READ "${INPUT}" CONTENT)
file(WRITE "${OUTPUT}" "// Generado por cmake/embed.cmake desde ${INPUT}. No editar.\n#pragma once\nconstexpr char ${NAME}[] = R\"ANDROMEDA_EMBED(${CONTENT})ANDROMEDA_EMBED\";\n")
