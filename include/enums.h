#pragma once
#include <string>
enum struct Lado
{
    Par,
    Impar
};
enum struct EstadoCV
{
    Libre,
    Prenormalizado,
    OcupadoPar,
    OcupadoImpar,
    Ocupado
};
enum struct EstadoCanton
{
    Libre,
    OcupadoMismoSentido,
    Ocupado,
};
enum struct Aspecto
{
    Parada,
    RebaseAutorizado,
    IndicadoraDesviada,
    IndicadoraDirecta,
    MovimientoAutorizado,
    RebaseAutorizadoDestellos,
    ParadaSelectiva,
    ParadaSelectivaDestellos,
    Precaucion,
    ParadaDiferida,
    AnuncioParada,
    AnuncioPrecaucion,
    PreanuncioParada,
    ViaLibreCondicional,
    ViaLibre,
};
enum struct ReconocimientoAnuncioPrecaucion
{
    Inactivo,
    NoReconocido,
    Reconocido,
    PerdidaReconocimiento
};
enum struct EstadoBloqueo
{
    Desbloqueo,
    BloqueoPar,
    BloqueoImpar,
    SinDatos,
};
enum struct TipoMovimiento
{
    Ninguno,
    Itinerario,
    Maniobra,
    Rebase,
};
enum struct EstadoFAI
{
    EnEspera,
    Solicitud,
    AperturaNoPosible,
    AperturaNoPosibleReconocida,
    Activo,
    Cancelado
};
enum struct TipoFAI
{
    Proximidad,
    ProximidadDireccional,
    Reserva
};
enum struct CompatibilidadManiobra
{
    Incompatible, // Bloqueo y movimientos prohibidos
    IncompatibleBloqueo, // Maniobras permitidas, bloqueo prohibido
    IncompatibleMovimiento, // Bloqueo permitido, movimientos prohibidos
    IncompatibleItinerario, // Maniobras y bloqueo permitido, itinerario prohibido
    Compatible, // Movimientos y bloqueo permitido
};
enum struct TipoSeñal
{
    Entrada,
    Salida,
    Avanzada,
    Maniobra,
    Retroceso,
    Intermedia,
    PostePuntoProtegido,
};
enum struct ClaseSeñal
{
    AbsolutaFocos,
    PermisivaFocos,
    Virtual,
    Avanzada,
    Indicadora
};
enum struct TipoIndicadora
{
    Agujas,
    Direccion,
    Salida
};
enum struct FocoSeñal
{
    V,
    R,
    Bh,
    Bv,
    Bc,
    Az,
    A,
    Pantalla=8,
};
enum struct EstadoFocoSeñal
{
    Apagado,
    Intermitente,
    Encendido,
    Fundido
};
enum struct ACTC
{
    NoNecesaria,
    Concedida,
    Denegada,
};
enum struct TipoDestino
{
    Señal,
    Colateral,
    FinalVia,
};
enum struct RespuestaMando
{
    Aceptado,
    MandoEspecialNecesario,
    MandoEspecialEnCurso,
    MandoEspecialNoPermitido,
    OrdenNoAplicable,
    OrdenRechazada,
    OrdenDesconocida,
    NoMando,
};
enum struct TipoBloqueo
{
    BAU,
    BAD,
    BAB,
    BLAU,
    BLAD,
    BLAB,
};
enum struct TipoSeccion
{
    Lineal,
    Cruzamiento,
    Aguja
};
enum struct LadoAguja
{
    Recto,
    Izquierda,
    Derecha
};
enum struct PosicionAguja
{
    Normal,
    Invertida,
};
enum struct TipoPN
{
    Automatico,
    Afectado,
    Enclavado
};
enum struct TipoSoneria
{
    Apagada,
    EstablecimientoBloqueo,
    OcupacionProximidad,
    Averia
};
enum struct TipoAlarma
{
    MA,
    AG,
    PN,
    FI,
    EI,
    EL,
    EN,
    EA,
    SE,
    OR,
    OV,
    CE,
    EM,
    CB,
    NB,
    DE,
    CF,
    RE
};
inline Lado opp_lado(Lado lado)
{
    return lado == Lado::Par ? Lado::Impar : Lado::Par;
}
std::string to_string(Lado lado);
std::string to_string(EstadoCV estado);
std::string to_string(Aspecto aspecto);
std::string to_string(ReconocimientoAnuncioPrecaucion rec);
std::string to_string(EstadoBloqueo estado);
std::string to_string(EstadoCanton estado);
std::string to_string(TipoMovimiento tipo);
std::string to_string(CompatibilidadManiobra comp);
std::string to_string(TipoSeñal tipo);
std::string to_string(ClaseSeñal clase);
std::string to_string(ACTC actc);
std::string to_string(TipoBloqueo tipo);
std::string to_string(TipoPN tipo);
std::string to_string(TipoSoneria soneria);
std::string to_string(TipoSeccion tipo);
#ifndef WITHOUT_JSON
#include "json.h"
void to_json(json &j, const Lado &lado);
void from_json(const json &j, Lado &lado);
void to_json(json &j, const EstadoCV &estado);
void from_json(const json &j, EstadoCV &estado);
void to_json(json &j, const EstadoBloqueo &estado);
void from_json(const json &j, EstadoBloqueo &estado);
void to_json(json &j, const EstadoCanton &estado);
void from_json(const json &j, EstadoCanton &estado);
void to_json(json &j, const TipoMovimiento &tipo);
void from_json(const json &j, TipoMovimiento &tipo);
void from_json(const json &j, TipoFAI &tipo);
void to_json(json &j, const CompatibilidadManiobra &comp);
void from_json(const json &j, CompatibilidadManiobra &comp);
void to_json(json &j, const TipoSeñal &tipo);
void from_json(const json &j, TipoSeñal &tipo);
void to_json(json &j, const TipoIndicadora &tipo);
void from_json(const json &j, TipoIndicadora &tipo);
void to_json(json &j, const ClaseSeñal &clase);
void from_json(const json &j, ClaseSeñal &clase);
void to_json(json &j, const Aspecto &asp);
void from_json(const json &j, Aspecto &asp);
void to_json(json &j, const ReconocimientoAnuncioPrecaucion &rec);
void from_json(const json &j, ReconocimientoAnuncioPrecaucion &rec);
void to_json(json &j, const ACTC &actc);
void from_json(const json &j, ACTC &actc);
void from_json(const json &j, TipoDestino &tipo);
void to_json(json &j, const TipoBloqueo &tipo);
void from_json(const json &j, TipoBloqueo &tipo);
void to_json(json &j, const TipoPN &tipo);
void from_json(const json &j, TipoPN &tipo);
void to_json(json &j, const TipoSoneria &tipo);
void from_json(const json &j, TipoSoneria &tipo);
void to_json(json &j, const TipoSeccion &tipo);
void from_json(const json &j, TipoSeccion &tipo);
#endif
