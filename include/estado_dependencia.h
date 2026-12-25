#pragma once
#include "estado_mando.h"
struct estado_dependencia
{
    estado_mando mando;
    bool cerrada = false;
    bool operator==(const estado_dependencia &o) const = default;
};
#ifndef WITHOUT_JSON
#include "json.h"
void to_json(json &j, const estado_dependencia &estado);
void from_json(const json &j, estado_dependencia &estado);
#endif
