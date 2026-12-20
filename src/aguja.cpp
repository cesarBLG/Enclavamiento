#include "aguja.h"
#include "ruta.h"
#include "items.h"
aguja::aguja(const id_elemento &id, const json &j) : seccion_via(id, j, TipoSeccion::Aguja), lado(j["Lado"]), topic_mando("aguja/"+id_to_mqtt(id.id)+"/mando")
{
    if (j.contains("SecciónPunta")) siguientes_secciones[opp_lado(lado)] = {conexion(id.dependencia, j["SecciónPunta"])};
    if (j.contains("SeccionesTalón")) {
        for (auto &jt : j["SeccionesTalón"]) {
            siguientes_secciones[lado].push_back(conexion(id.dependencia, jt));
        }
    }
    talonable = j.value("Talonable", false);
    if (j.contains("PosiciónMuelle")) {
        talonable = true;
        talonable_muelle = j["PosiciónMuelle"] == 1 ? PosicionAguja::Invertida : PosicionAguja::Normal;
    }
    all_outs[lado][0] = {0,1};
    all_outs[opp_lado(lado)][0].insert(0);
    all_outs[opp_lado(lado)][1].insert(0);
    velocidades_agujas[lados<int>::from_directional(0, 1, lado)] = j.value("VelocidadDesviada", velocidad_agujas({30, LadoAguja::Derecha}));
    subscribe("aguja/"+id_to_mqtt(id.id)+"/comprobacion");
    update();
}
void aguja::update()
{
    if (talonable_muelle && (!mandada || mandada->first != talonable_muelle)) mandada = {*talonable_muelle, 0};
    if (talonable) {
        active_outs[opp_lado(lado)][0] = 0;
        active_outs[opp_lado(lado)][1] = 0;
    } else if (comprobacion) {
        bool invertida = comprobacion == PosicionAguja::Invertida;
        active_outs[opp_lado(lado)][invertida ? 1 : 0] = 0;
        active_outs[opp_lado(lado)][invertida ? 0 : 1] = -1;
    } else {
        active_outs[opp_lado(lado)][0] = -1;
        active_outs[opp_lado(lado)][1] = -1;
    }
    active_outs[lado][0] = comprobacion == PosicionAguja::Invertida ? 1 : (comprobacion ? 0 : -1);

    if (mandada) {
        if (mandada->second != 0) {
            if (mandada->first == comprobacion) {
                mandada->second = 0;
            } else if (get_milliseconds() - mandada->second > 15000) {
                dependencias[id.dependencia]->set_alarma(TipoAlarma::MA, this, 2, true);
                mandada->second = 0;
            }
        }
        if (mandada->first == comprobacion) {
            dependencias[id.dependencia]->set_alarma(TipoAlarma::MA, this, 0);
        }
    }

    remota_cambio_elemento("sec", id);
}
void aguja::message_aguja(const std::string &comp)
{
    auto prev = comprobacion;
    if (comp == "0") comprobacion = PosicionAguja::Normal;
    else if (comp == "1") comprobacion = PosicionAguja::Invertida;
    else comprobacion = std::nullopt;
    if (comprobacion != prev) {
        if (comprobacion == PosicionAguja::Normal) log(id, "comprobando a normal", LOG_INFO);
        else if (comprobacion == PosicionAguja::Invertida) log(id, "comprobando a invertida", LOG_INFO);
        else log(id, "sin comprobación", LOG_INFO);
    }
    for (auto it = requerida_movimiento.begin(); it != requerida_movimiento.end(); ) {
        if (it->second == comprobacion) {
            it = requerida_movimiento.erase(it);
        } else {
            ++it;
        }
    }
    if (!mandada && comprobacion) mandada = {*comprobacion, 0};
    if (mandada && prev && *prev == mandada->first && comprobacion != mandada->first) dependencias[id.dependencia]->set_alarma(TipoAlarma::MA, this, 1);
    update();
}
bool aguja::mover(PosicionAguja pos, bool anular_pedal)
{
    if (!posible_mover(pos, anular_pedal)) return false;
    if (escape != nullptr && (pos == PosicionAguja::Normal || !escape->talonable)) {
        escape->escape = nullptr;
        escape->mover(pos, anular_pedal);
        escape->escape = this;
    }
    if (comprobacion == pos) {
        if (mandada && mandada->first != pos) {
            mandada = {pos, 0};
            update();
        }
        return true;
    }
    mandada = {pos, get_milliseconds()};
    dependencias[id.dependencia]->set_alarma(TipoAlarma::MA, this, 1);
    if (mandada->second == 0) mandada->second = 1;
    comprobacion = std::nullopt;
    send_message(topic_mando, pos == PosicionAguja::Invertida ? "1" : "0");
    update();
    log(id, pos == PosicionAguja::Invertida ? "mandada a invertida" : "mandada a normal");
    return true;
}
RespuestaMando aguja::mando(const std::string &cmd, int me)
{
    if (me_pendiente && me == 0) return RespuestaMando::MandoEspecialEnCurso;
    bool pend = me_pendiente;
    me_pendiente = false;
    if (me < 0) return pend ? RespuestaMando::Aceptado : RespuestaMando::OrdenRechazada;
    if (cmd == "MAT") {
        if (talonable_muelle) {
            talonable_muelle = talonable_muelle == PosicionAguja::Invertida ? PosicionAguja::Normal : PosicionAguja::Invertida;
            update();
            dependencias[id.dependencia]->calcular_vinculacion_bloqueos();
            return RespuestaMando::Aceptado;
        }
    } else if (cmd == "ATN") {
        if (talonable_muelle != PosicionAguja::Normal) {
            talonable_muelle = PosicionAguja::Normal;
            update();
            dependencias[id.dependencia]->calcular_vinculacion_bloqueos();
            return RespuestaMando::Aceptado;
        }
    } else if (cmd == "ATI") {
        if (talonable_muelle != PosicionAguja::Invertida) {
            talonable_muelle = PosicionAguja::Invertida;
            update();
            return RespuestaMando::Aceptado;
        }
    } else if (cmd == "MA" || cmd == "MAG" || cmd == "AN" || cmd == "AI") {
        PosicionAguja pos;
        if (cmd == "AN" || ((cmd == "MA" || cmd == "MAG") && !mandada && comprobacion && *comprobacion == PosicionAguja::Invertida) || ((cmd == "MA" || cmd == "MAG") && mandada && mandada->first == PosicionAguja::Invertida))
            pos = PosicionAguja::Normal;
        else if (cmd == "AI" || ((cmd == "MA" || cmd == "MAG") && !mandada && comprobacion && *comprobacion == PosicionAguja::Normal) || ((cmd == "MA" || cmd == "MAG") && mandada && mandada->first == PosicionAguja::Normal))
            pos = PosicionAguja::Invertida;
        else
            return RespuestaMando::OrdenRechazada;
        if (mover(pos))
            return RespuestaMando::Aceptado;
    } else if (cmd == "MAE" || cmd == "ANE" || cmd == "AIE") {
        PosicionAguja pos;
        if (cmd == "ANE" || (cmd == "MAE" && !mandada && comprobacion && *comprobacion == PosicionAguja::Invertida) || (cmd == "MA" && mandada && mandada->first == PosicionAguja::Invertida))
            pos = PosicionAguja::Normal;
        else if (cmd == "AIE" || (cmd == "MAE" && !mandada && comprobacion && *comprobacion == PosicionAguja::Normal) || (cmd == "MA" && mandada && mandada->first == PosicionAguja::Normal))
            pos = PosicionAguja::Invertida;
        else
            return RespuestaMando::OrdenRechazada;
        if (me) {
            if (mover(pos, true))
                return RespuestaMando::Aceptado;
        } else {
            me_pendiente = true;
            remota_cambio_elemento("sec", id);
            return RespuestaMando::MandoEspecialNecesario;
        }
    } else if (cmd == "BA" && !bloqueo) {
        bloqueo = true;
        log(id, "bloqueo aguja", LOG_DEBUG);
        return RespuestaMando::Aceptado;
    } else if (cmd == "ABA" && bloqueo) {
        if (me) {
            bloqueo = false;
            log(id, "desbloqueo aguja", LOG_DEBUG);
            remota_cambio_elemento("sec", id);
            return RespuestaMando::Aceptado;
        } else {
            me_pendiente = true;
            remota_cambio_elemento("sec", id);
            return RespuestaMando::MandoEspecialNecesario;
        }
    } else if (cmd == "BIA") {
        return seccion_via::mando("BIV", me);
    } else if (cmd == "DIA") {
        return seccion_via::mando("DIV", me);
    }
    return RespuestaMando::OrdenRechazada;
}
RemotaAG aguja::get_estado_remota()
{
    RemotaAG r;
    r.AG_DAT = 1;
    r.AG_ME = me_pendiente ? 1 : 0;
    r.AG_BIA = bloqueo_seccion ? 1 : 0;
    r.AG_OCUP_TIPO = cv_seccion != nullptr && cv_seccion->ocupacion_intempestiva ? 1 : 0;
    if (cv_seccion != nullptr && cv_seccion->get_state() > EstadoCV::Prenormalizado && (cv_seccion->ocupacion_intempestiva || ocupacion_outs[opp_lado(lado)] >= 0 || cv_seccion->is_averia())) r.AG_EST = 3;
    else if (ruta_asegurada && ruta_asegurada->ruta_asegurada->tipo == TipoMovimiento::Maniobra) r.AG_EST = 2;
    else if (ruta_asegurada && (ruta_asegurada->ruta_asegurada->tipo == TipoMovimiento::Itinerario || ruta_asegurada->ruta_asegurada->tipo == TipoMovimiento::Rebase)) r.AG_EST = 1;
    else if (cv_seccion != nullptr && cv_seccion->get_state() == EstadoCV::Prenormalizado) r.AG_EST = 3;
    else r.AG_EST = 0;
    if (cv_seccion != nullptr && (cv_seccion->ocupacion_intempestiva || cv_seccion->is_averia())) r.AG_DIR = 0;
    else if (ocupacion_outs[Lado::Impar] >= 0 && ocupacion_outs[Lado::Par] >= 0) r.AG_DIR = ocupacion_outs[lado] == 1 ? 2 : 1;
    else if (ruta_asegurada) r.AG_DIR = ruta_asegurada->outs[lado] == 1 ? 2 : 1;
    else r.AG_DIR = 0;
    r.AG_DES_N = 0;
    r.AG_DES_I = 0;
    for (auto &[n, mov] : deslizamiento) {
        if (!n->accesible) continue;
        std::optional<PosicionAguja> pos;
        auto &posicion_aparatos = n->deslizamiento->deslizamientos_orientados[n->deslizamiento->deslizamiento_activo];
        auto it = posicion_aparatos.find(this);
        if (it != posicion_aparatos.end()) pos = get_posicion(it->second);
        else if (comprobacion) pos = comprobacion;

        int in = get_in(n->prev, n->dir);
        bool norm = false;
        bool inv = false;
        if (lado == n->dir) {
            if (pos != PosicionAguja::Normal) inv = true;
            if (pos != PosicionAguja::Invertida) norm = true;
        } else {
            if (in == 0) norm = true;
            else if (in == 1) inv = true;
        }
        if (norm) {
            if (mov->tipo != TipoMovimiento::Maniobra) r.AG_DES_N = 1;
            else if (r.AG_DES_N == 0) r.AG_DES_N = 2;
        }
        if (inv) {
            if (mov->tipo != TipoMovimiento::Maniobra) r.AG_DES_I = 1;
            else if (r.AG_DES_I == 0) r.AG_DES_I = 2;
        }
    }
    if (comprobacion == PosicionAguja::Normal && (!mandada || mandada->first == comprobacion)) r.AG_COMP = 3;
    else if (comprobacion == PosicionAguja::Invertida && (!mandada || mandada->first == comprobacion)) r.AG_COMP = 4;
    else if (mandada && mandada->first == PosicionAguja::Normal) r.AG_COMP = 1;
    else if (mandada && mandada->first == PosicionAguja::Invertida) r.AG_COMP = 2;
    else r.AG_COMP = 0;
    r.AG_BA = bloqueo ? 1 : 0;
    if (!enclavada.empty()) r.AG_ENC = 1;
    else if (!requerida_movimiento.empty()) r.AG_ENC = 2;
    else r.AG_ENC = 0;
    if ((comprobacion != PosicionAguja::Invertida && afectada_galibo(lados<int>::from_directional(0, 0, lado))) || (comprobacion != PosicionAguja::Normal && afectada_galibo(lados<int>::from_directional(0, 1, lado)))) r.AG_GAL = 1;
    else r.AG_GAL = 0;
    return r;
}
seccion_via *aguja::ruta_fija(seccion_via *prev, Lado &dir)
{
    if (!talonable_muelle && !bloqueo) {
        auto it = dependencias.find(id.dependencia);
        if (it != dependencias.end() && !it->second->cerrada) {
            bool enclavada_movimiento = false;
            // Ruta fija si está enclavada por movimiento especial (p. ej. autorizacion entrada/salida, servicio intermitente)
            for (auto &enc : enclavada) {
                if (!enc->es_ruta) enclavada_movimiento = true;
            }
            if (!enclavada_movimiento) return nullptr;
        }
    }
    int pin_fijo = -1;
    if (talonable_muelle) pin_fijo = talonable_muelle == PosicionAguja::Invertida ? 1 : 0;
    else if (mandada) pin_fijo = mandada->first == PosicionAguja::Invertida ? 1 : 0;
    int out = -1;
    if (dir == lado) {
        out = pin_fijo;
    } else {
        int in = get_in(prev, dir);
        if (in != pin_fijo) return nullptr;
        out = 0;
    }
    if (out < 0 || out >= siguientes_secciones[dir].size()) return nullptr;
    auto p = siguientes_secciones[dir][out];
    if (p.invertir_paridad) dir = opp_lado(dir);
    return secciones[p.id];
}
void aguja::set_escape(aguja *ag)
{
    escape = ag;
}
