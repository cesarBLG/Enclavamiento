#pragma once
#include <enclavamiento.h>
#include "topology.h"
#include "remota.h"
#include "deslizamiento.h"
class ruta;
class frontera;
class señal_impl;
class bloqueo;
struct nodo_proximidad
{
    seccion_via *seccion;
    seccion_via *siguiente;
    Lado dir;
    std::vector<std::unique_ptr<nodo_proximidad>> prev_nodos;
    nodo_proximidad *prev_activo = nullptr;
    int zona;
    bool activo=false;
    nodo_proximidad(seccion_via *seccion, seccion_via *siguiente, Lado dir, const std::set<id_elemento> &cvs_inicio_proximidad, int zona);
    void update(bool activo=false);
};
struct proximidad
{
    señal_impl *señal_fin;
    std::unique_ptr<nodo_proximidad> root;
    std::set<id_elemento> secciones_inicio_proximidad;
    bool forzar_zona_2;
    proximidad() = default;
    proximidad(señal_impl *señal_inicio, const std::set<id_elemento> &cvs_inicio_proximidad);
    void update()
    {
        if (root != nullptr) root->update(true);
    }
};
struct señal
{
    const id_elemento id;
    const Lado lado;
    const int pin;
    seccion_via * const seccion;
    ClaseSeñal clase;
    señal(const id_elemento &id, const json &j, ClaseSeñal clase_defecto);
    virtual ~señal() {}
};
class señal_fundamental : public señal, public estado_señal
{
public:
    const std::optional<id_elemento> bloqueo_asociado;
    const TipoSeñal tipo;
    frontera *frontera_entrada=nullptr;
    estado_inicio_ruta estado_inicio;
    señal_fundamental(const id_elemento &id, const json &j, ClaseSeñal clase_defecto);
    aspecto_extendido get_state()
    {
        return aspecto;
    }
    virtual void message_señal(estado_señal est)
    {
        *((estado_señal*)this) = est;
    }
    virtual void message_inicio(estado_inicio_ruta est)
    {
        estado_inicio = est;
    }
};
class señal_fundamental_impl : public señal_fundamental
{
public:
    const std::string topic;
protected:
    std::map<FocoSeñal,EstadoFocoSeñal> estado_foco_señal;
    std::vector<EstadoFocoSeñal> estado_pantalla;
    int64_t ultimo_cambio_focos = 0;
    int64_t ultimo_cambio_focos_campo = 0;
    bool deteccion_fusion_fria = false;
    bool apagada = false;
    bool fusion = false;
    std::set<Aspecto> aspectos_disponibles;
    std::vector<velocidad_agujas> aspectos_pantalla;
    int pajarita;
    int velocidad_tramo;
    std::map<Aspecto, std::vector<std::map<FocoSeñal, EstadoFocoSeñal>>> combinaciones_focos;
    ReconocimientoAnuncioPrecaucion aprec_reconocido;
    señal_fundamental *sig_señal=nullptr;
    señal_fundamental *sig_señal_focos = nullptr;
    aspecto_extendido aspecto_bloqueado = Aspecto::ViaLibre;
    std::map<id_elemento,std::map<aspecto_extendido, aspecto_extendido>> aspectos_maximos_anterior_señal;
public:
    señal_fundamental_impl(const id_elemento &id, const json &j, ClaseSeñal clase_defecto=ClaseSeñal::AbsolutaFocos);
protected:
    static inline Aspecto get_aspecto_degradado(Aspecto asp)
    {
        switch (asp) {
            case Aspecto::ViaLibre:
                return Aspecto::ViaLibreCondicional;
            case Aspecto::ViaLibreCondicional:
                return Aspecto::PreanuncioParada;
            case Aspecto::PreanuncioParada:
            case Aspecto::AnuncioPrecaucion:
                return Aspecto::AnuncioParada;
            case Aspecto::AnuncioParada:
                return Aspecto::Precaucion;
            case Aspecto::Precaucion:
                return Aspecto::ParadaSelectivaDestellos;
            case Aspecto::ParadaSelectivaDestellos:
                return Aspecto::ParadaSelectiva;
            case Aspecto::IndicadoraDesviada:
            case Aspecto::IndicadoraDirecta:
            case Aspecto::MovimientoAutorizado:
                return asp;
            default:
                return Aspecto::Parada;
        }
    }
    aspecto_extendido get_aspecto_degradado(aspecto_extendido asp)
    {
        if (asp.velocidad.velocidad > 0) {
            velocidad_agujas current;
            if (aspecto == Aspecto::AnuncioPrecaucion || aspecto == Aspecto::PreanuncioParada) {
                for (auto &v : aspectos_pantalla) {
                    if (v.posicion != asp.velocidad.posicion || v.velocidad >= asp.velocidad.velocidad) continue;
                    if (v.velocidad > current.velocidad) {
                        current = v;
                    }
                }
            }
            if (aspecto == Aspecto::AnuncioPrecaucion && current.velocidad < pajarita && (pajarita < asp.velocidad.velocidad || (pajarita == asp.velocidad.velocidad && asp.velocidad.posicion != LadoAguja::Recto)))
                current = {pajarita, LadoAguja::Recto};
            return {asp.aspecto, current};
        }
        Aspecto newasp = get_aspecto_degradado(asp.aspecto);
        if (newasp == asp.aspecto) return asp;
        return {newasp, velocidad_agujas::max()};
    }
    bool is_aspecto_disponible(aspecto_extendido asp)
    { 
        if (!aspectos_disponibles.contains(asp.aspecto)) return false;
        if (asp.aspecto == Aspecto::AnuncioPrecaucion && asp.velocidad.velocidad == pajarita && asp.velocidad.posicion == LadoAguja::Recto) return true;
        if (asp.velocidad.velocidad > 0) {
            if (asp.aspecto == Aspecto::PreanuncioParada || asp.aspecto == Aspecto::AnuncioPrecaucion) {
                for (auto &v : aspectos_pantalla) {
                    if (v == asp.velocidad) return true;
                }
            }
            return false;
        } else if (asp.aspecto == Aspecto::PreanuncioParada || asp.aspecto == Aspecto::AnuncioPrecaucion) {
            return false;
        }
        return true;
    }
    aspecto_extendido get_aspecto_anterior(aspecto_extendido asp)
    {
        id_elemento id;
        if (sig_señal_focos != nullptr) id = sig_señal_focos->id;
        if (aspectos_maximos_anterior_señal.find(id) == aspectos_maximos_anterior_señal.end()) id = id_elemento();
        return (--aspectos_maximos_anterior_señal[id].upper_bound(asp))->second;
    }
    void determinar_focos();
public:
    bool normalizar_fusion();
    bool is_fundida() { return fusion; }
    void message_señal(estado_señal est) override {}
    void message_inicio(estado_inicio_ruta est) override {}
    void message_señal_campo(unsigned int focos_mask)
    {
        for (auto &[foco, estado] : estado_foco_señal) {
            auto estado_campo = (EstadoFocoSeñal)((focos_mask>>(2*(int)foco)) & 3);
            if (estado_campo == EstadoFocoSeñal::Fundido) deteccion_fusion_fria = true;
            if (estado_campo > EstadoFocoSeñal::Apagado || estado != EstadoFocoSeñal::Fundido || deteccion_fusion_fria)
                estado = estado_campo;
        }
        int pantalla = focos_mask>>(2*(int)FocoSeñal::Pantalla);
        for (int i=0; i<estado_pantalla.size(); i++) {
            estado_pantalla[i] = pantalla == i + 1 ? EstadoFocoSeñal::Encendido : EstadoFocoSeñal::Apagado;
        }
        ultimo_cambio_focos_campo = get_milliseconds();
    }
    virtual RemotaSIG get_estado_remota_sig();
};
struct elemento_bañera
{
    seccion_via *seccion;
    lados<int> outs;
    Lado dir;
};
class señal_impl : public señal_fundamental_impl
{
public:
    const std::string topic_inicio;
    seccion_via * const seccion_prev;
    const Lado lado_prev;

    proximidad proximidad_señal;
    std::map<TipoMovimiento, ruta_deslizamiento*> deslizamientos;
protected:
    std::map<EstadoCanton, aspecto_extendido> aspecto_maximo_ocupacion;

    bloqueo *bloqueo_asociado_obj=nullptr;

    bool me_pendiente = false;
    bool rebasada;

    int64_t ultimo_paso_abierta;
    int64_t ultimo_paso;
    int64_t espaciado_apertura;
    bool paso_circulacion = false;

    bool itinerarios_desviada = false;
    ReconocimientoAnuncioPrecaucion aprec_anterior_reconocido = ReconocimientoAnuncioPrecaucion::Inactivo;
    int64_t inicio_aprec = 0;
    Aspecto aspecto_desviada = Aspecto::AnuncioParada;
    bool aprec_anterior = true;
    std::map<id_elemento, std::vector<std::vector<elemento_bañera>>> bañeras;

    bool is_aspecto_disponible(aspecto_extendido asp);

public:
    bool clear_request=false;
    movimiento *ruta_activa=nullptr;

    bool ruta_necesaria = true;
    bool cierre_stick = true;
    bool abierta_desbloqueo = false;
    bool abierta_bloqueo_receptor = false;

    movimiento *ruta_fin=nullptr;
    ruta *ruta_fai=nullptr;
    bool bloqueo_señal = false;
    bool sucesion_automatica = false;

    frontera *frontera_salida=nullptr;

    señal_impl(const id_elemento &id, const json &j);
    void send_state(bool aspecto=true, bool inicio=true)
    {
        if (aspecto) send_message(topic, json(*(estado_señal*)this).dump());
        if (inicio && tipo != TipoSeñal::Avanzada && tipo != TipoSeñal::Intermedia) send_message(topic_inicio, json(estado_inicio).dump());
    }
    void determinar_aspecto();
public:
    void update();
    void message_cv(const id_elemento &id, estado_cv ev);
    cv* get_cv_inicio();
    void ruta_mandada(movimiento *m)
    {
        ruta_activa = m;
        clear_request = true;
        aspecto_bloqueado = Aspecto::ViaLibre;
        normalizar_fusion();
    }
    RespuestaMando mando(const std::string &cmd, int me);
    RemotaSIG get_estado_remota_sig() override;
    RemotaIMV get_estado_remota_imv();
    RemotaPV get_estado_remota_pv();
    estado_inicio_ruta get_estado_inicio();
    ruta_deslizamiento *get_deslizamiento(movimiento *m);
    bool is_rebasada() { return rebasada; }
    void set_reconocimiento_aprec(ReconocimientoAnuncioPrecaucion rec)
    {
        aprec_anterior_reconocido = rec;
    }
};
class señal_avanzada_sin_parada : public señal_fundamental_impl
{
    aspecto_extendido aspecto_minimo = Aspecto::AnuncioParada;
    void determinar_aspecto();
    bool is_aspecto_disponible(aspecto_extendido asp)
    {
        if (asp < aspecto_minimo) return false;
        return señal_fundamental_impl::is_aspecto_disponible(asp); 
    }
    void send_state()
    {
        send_message(topic, json(*(estado_señal*)this).dump());
    }
public:
    señal_avanzada_sin_parada(const id_elemento &id, const json &j);
    void update();
};
