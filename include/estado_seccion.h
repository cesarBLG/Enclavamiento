#pragma once
#include "enums.h"
#include "lado.h"
#include "id_elemento.h"
#include <optional>
struct estado_reserva_seccion
{
    TipoMovimiento tipo = TipoMovimiento::Ninguno;
    id_elemento destino;
    std::optional<int> alternativo;
    std::optional<Lado> lado;
    lados<int> outs = {-1, -1};
    bool operator==(const estado_reserva_seccion &o) const = default;
};
struct estado_seccion
{
    EstadoCV estado_cv = EstadoCV::Libre;
    bool ocupacion_intempestiva = false;
    std::optional<estado_reserva_seccion> reserva;
    bool bv = false;
    bool me_pendiente = false;
    bool sin_datos = false;
    bool operator==(const estado_seccion &o) const = default;
};
#ifndef WITHOUT_JSON
#include "json.h"
void to_json(json &j, const estado_reserva_seccion &reserva);
void from_json(const json &j, estado_reserva_seccion &reserva);
void to_json(json &j, const estado_seccion &estado);
void from_json(const json &j, estado_seccion &estado);
#endif
