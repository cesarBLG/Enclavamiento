#include "topology.h"
#include "ruta.h"
#include "items.h"
#include "pn_enclavado.h"
seccion_via::seccion_via(const id_elemento &id, const json &j, TipoSeccion tipo) : id(id), bloqueo_asociado(j.contains("Bloqueo") ? std::optional<id_elemento>(id_elemento::from_default_dep(j["Bloqueo"], id.dependencia)) : std::nullopt), tipo(tipo), topic("seccion/"+id_to_mqtt(id.id)+"/state")
{
    if (tipo == TipoSeccion::Lineal || tipo == TipoSeccion::Cruzamiento) {
        for (int i=0; i<(tipo == TipoSeccion::Cruzamiento ? 2 : 1); i++) {
            for (auto &l : {Lado::Impar, Lado::Par}) {
                active_outs[l][i] = i;
                all_outs[l][i].insert(i);
            }
        }
    }
    id_cv = id_elemento::from_default_dep(j.value("CV", id.id), id.dependencia);
    auto cv_it = cvs.find(id_cv);
    if (cv_it != cvs.end()) {
        cv_seccion = cvs[id_cv];
        id_cv = cv_seccion->id;
        cv_seccion->secciones.insert(this);
    } else {
        cv_seccion = nullptr;
    }
    if (j.contains("Conexiones")) {
        lados<json> jconex = j["Conexiones"];
        for (auto l : {Lado::Impar, Lado::Par}) {
            auto &jl = jconex[l];
            if (jl.is_null()) continue;
            if (jl.is_array()) {
                for (auto &jsec : jl) {
                    siguientes_secciones[l].push_back(conexion(id.dependencia, jsec));
                }
            } else {
                siguientes_secciones[l].push_back(conexion(id.dependencia, jl));
            }
        }
    }
    if (j.contains("Flanco")) {
        for (auto &jf : j["Flanco"]) {
            proteccion_flanco.push_back(new flanco(this, jf));
        }
    }
    if (j.contains("PuntosNegros")) {
        for (auto &jg : j["PuntosNegros"]) {
            punto_negro pt(this, jg);
            puntos_negros.push_back(pt);
        }
    }
    trayecto = j.value("Trayecto", bloqueo_asociado.has_value());
    estacionamiento = j.value("Estacionamiento", false);
}
seccion_via::conexion::conexion(const std::string &dep, const json &j)
{
    if (j.contains("Id")) {
        id = id_elemento::from_default_dep(j["Id"], dep);
        invertir_paridad = j.value("InvertirParidad", false);
    } else if (j.is_null() || j == "") {
        id = id_elemento();
        invertir_paridad = false;
    } else {
        id = id_elemento::from_default_dep(j.get<std::string>(), dep);
        invertir_paridad = false;
    }
}
void seccion_via::asegurar(movimiento *ruta, lados<int> outs, std::optional<Lado> dir)
{
    if (ruta_asegurada || ruta == nullptr) return;
    auto r = reserva_seccion();
    r.ruta_asegurada = ruta;
    r.outs = outs;
    r.lado = dir;
    log(id, "reservada", LOG_DEBUG);
    ruta_asegurada = r;
    for (auto *f : proteccion_flanco) {
        if (f->in == r.outs[opp_lado(f->dir)])
            continue;
        f->activar(ruta);
    }
    remota_cambio_elemento("sec", id);
}
void seccion_via::asegurar_deslizamiento(movimiento *ruta, nodo_deslizamiento* nodo, bool activo, bool activo_seccion)
{
    if (activo) deslizamiento_potencial.insert(nodo);
    else deslizamiento_potencial.erase(nodo);
    if (activo_seccion) {
        if (deslizamiento.find(nodo) != deslizamiento.end()) return;
        deslizamiento[nodo] = ruta;
        log(id, "deslizamiento asegurado", LOG_DEBUG);
        remota_cambio_elemento("sec", id);
    } else {
        auto it = deslizamiento.find(nodo);
        if (it == deslizamiento.end()) return;
        deslizamiento.erase(it);
        remota_cambio_elemento("sec", id);
        for (auto &[n, r] : deslizamiento) {
            if (r == ruta) return;
        }
        log(id, "fin deslizamiento", LOG_DEBUG);
        liberar(ruta);
    }
}
void seccion_via::liberar(movimiento *ruta)
{
    if (ruta_asegurada && ruta_asegurada->ruta_asegurada == ruta) {
        log(id, "desenclavada");
        for (auto *pn : pns) {
            if (!ruta_asegurada->lado) {
                pn->desactivar_ruta(Lado::Impar);
                pn->desactivar_ruta(Lado::Par);
            } else {
                pn->desactivar_ruta(*ruta_asegurada->lado);
            }
        }
        for (auto *f : proteccion_flanco) {
            if (f->in == ruta_asegurada->outs[opp_lado(f->dir)])
                continue;
            f->desactivar(ruta_asegurada->ruta_asegurada);
        }
        ruta_asegurada = std::nullopt;
        remota_cambio_elemento("sec", id);
    }
}
bool seccion_via::invade_galibo(lados<int> outs, movimiento *ruta)
{
    // Comprobar si hay otra ruta asegurada incompatible por gálibo
    for (auto &pt : puntos_negros) {
        if (!pt.afectado_propio(outs)) continue;
        auto *sec = secciones[pt.seccion_causante];
        if (sec->ruta_asegurada && sec->ruta_asegurada->ruta_asegurada != ruta) {
            if (pt.afectado_ajeno(sec->ruta_asegurada->outs))
                return true;
        }
    }
    return false;
}
bool seccion_via::asegurar_posible(movimiento *ruta, lados<int> outs, std::optional<Lado> dir)
{
    if (cv_seccion != nullptr) {
        for (auto &sec : cv_seccion->secciones) {
            if (sec->is_asegurada() && !sec->is_asegurada(ruta)) return false;
        }
    }
    if (ruta_asegurada && ruta_asegurada->ruta_asegurada != ruta) return false;

    if (invade_galibo(outs, ruta)) return false;

    return true;
}
bool seccion_via::transitable(int in, Lado dir)
{
    if (in < 0) return false;
    int out = active_outs[dir][in];
    if (out < 0) return false;
    auto outs = lados<int>::from_directional(in, out, dir);

    if (afectada_galibo(outs)) return false;

    // Comprobar que no hay un deslizamiento que invada gálibo
    if (!ruta_asegurada) {
        if (invade_galibo(outs)) return false;
        for (auto &pt : puntos_negros) {
            if (!pt.afectado_propio(outs)) continue;
            auto *sec = secciones[pt.seccion_causante];
            for (auto &[desliz, r] : sec->deslizamiento) {
                if (desliz->invade_galibo(pt.pin_ajeno, desliz->deslizamiento->deslizamiento_activo))
                    return false;
            }
        }
    }

    for (auto*f : proteccion_flanco) {
        if (f->in == (dir == f->dir ? in : out))
            continue;
        if (!f->protegido(ruta_asegurada ? ruta_asegurada->ruta_asegurada : nullptr))
            return false;
    }
    if (ruta_asegurada && 
        ((ruta_asegurada->outs[dir] >= 0 && ruta_asegurada->outs[dir] != out) || 
        (ruta_asegurada->outs[opp_lado(dir)] >= 0 && ruta_asegurada->outs[opp_lado(dir)] != in))) {
        return false;
    }
    return true;
}
bool seccion_via::afectada_galibo(lados<int> outs)
{
    for (auto &pt : puntos_negros) {
        if (!pt.afectado_propio(outs)) continue;
        auto *sec = secciones[pt.seccion_causante];
        auto *cv = sec->get_cv();
        if (cv != nullptr && !cv_libre(cv->get_state())) {
            // Ocupación en la posición de falta de gálibo
            if (pt.afectado_ajeno(sec->ocupacion_outs))
                return true;
            // Ocupación en posición desconocida
            if (sec->ocupacion_outs[pt.pin_ajeno->first] < 0 && (cv->ocupacion_intempestiva || sec->ocupacion_outs[opp_lado(pt.pin_ajeno->first)] >= 0))
                return true;
            // Posición actual desconocida
            int in2 = sec->active_outs[opp_lado(pt.pin_ajeno->first)][pt.pin_ajeno->second];
            for (auto &[in3,out3] : sec->active_outs[pt.pin_ajeno->first]) {
                if ((out3 < 0 && in2 == in3) || (out3 == pt.pin_ajeno->second && sec->ocupacion_outs[opp_lado(pt.pin_ajeno->first)] == in3))
                    return true;
            }
        }
    }
    return false;
}
TipoMovimiento seccion_via::get_tipo_movimiento()
{
    if (ruta_asegurada)
        return ruta_asegurada->ruta_asegurada->tipo;
    if (bloqueo_asociado) {
        if (bloqueo_act.estado != EstadoBloqueo::Desbloqueo && bloqueo_act.estado != EstadoBloqueo::SinDatos)
            return TipoMovimiento::Itinerario;
        for (auto l : {Lado::Impar, Lado::Par}) {
            if (bloqueo_act.ruta[l] == TipoMovimiento::Maniobra && bloqueo_act.maniobra_compatible[l] == CompatibilidadManiobra::Incompatible)
                return TipoMovimiento::Maniobra;
        }
    }
    return TipoMovimiento::Ninguno;
}
std::optional<Lado> seccion_via::get_lado_movimiento()
{
    if (ruta_asegurada)
        return ruta_asegurada->lado;
    if (bloqueo_asociado) {
        if (bloqueo_act.estado == EstadoBloqueo::BloqueoImpar)
            return Lado::Impar;
        if (bloqueo_act.estado == EstadoBloqueo::BloqueoPar)
            return Lado::Par;
    }
    return {};
}
void seccion_via::message_cv(const id_elemento &id, estado_cv ev)
{
    if (id != id_cv) return;

    std::optional<reserva_seccion> ruta_asegurada_cv;
    for (auto *sec : cv_seccion->secciones) {
        if (sec->ruta_asegurada) {
            ruta_asegurada_cv = sec->ruta_asegurada;
            break;
        }
    }
    bool intempestiva = false;
    if ((ev.evento && ev.evento->ocupacion || (!ev.evento && cv_libre(ev.estado_previo))) && !cv_libre(ev.estado)) {
        if (ev.averia) {
            intempestiva = true;
        } if (bloqueo_asociado && !ruta_asegurada_cv) {
            std::optional<Lado> l;
            if (bloqueo_act.estado == EstadoBloqueo::BloqueoImpar) l = Lado::Impar;
            else if (bloqueo_act.estado == EstadoBloqueo::BloqueoPar) l = Lado::Par;
            else if (bloqueo_act.estado != EstadoBloqueo::Desbloqueo) intempestiva = true;
            if (ev.evento) {
                if (l == opp_lado(ev.evento->lado)) intempestiva = true;
                else l = ev.evento->lado;
            } else if (!l) {
                intempestiva = true;
            }
            if (l && !intempestiva) {
                auto &secs = siguientes_secciones[opp_lado(*l)];
                if (secs.size() == 1) {
                    auto *sec = secciones[secs[0].id];
                    bool prev_intempestiva = sec->get_cv() != nullptr && (cv_libre(sec->get_cv()->get_state()) || sec->get_cv()->ocupacion_intempestiva);
                    if (sec->bloqueo_asociado) {
                        if (bloqueo_act.estado == EstadoBloqueo::Desbloqueo || prev_intempestiva)
                            intempestiva = true;
                    } else if (!bloqueo_act.estacion_cerrada[*l]) {
                        if (bloqueo_act.estado == EstadoBloqueo::Desbloqueo || (prev_intempestiva && !sec->is_estacionamiento()))
                            intempestiva = true;
                    }
                }
            }
        } else {
            if (!ruta_asegurada_cv) {
                // Si no hay ninguna ruta que discurra por el CV, es intempestiva
                intempestiva = true;
            } else if (ev.evento && ev.evento->seccion == this->id) {
                // Si se conoce el punto de entrada de la ocupación, comprobar que corresponde al de la ruta asegurada
                if (!ruta_asegurada || ruta_asegurada->outs[opp_lado(ev.evento->lado)] != ev.evento->pin || ruta_asegurada->lado == opp_lado(ev.evento->lado))
                    intempestiva = true;
            } else if (ruta_asegurada && ruta_asegurada->lado) {
                // Comprobar que el CV anterior está ocupado
                Lado opp = opp_lado(*ruta_asegurada->lado);
                int in = ruta_asegurada->outs[opp];
                if (in >= 0 && siguientes_secciones[opp].size() > in && siguientes_secciones[opp][in].id.id != "") {
                    auto *sec = secciones[siguientes_secciones[opp][in].id];
                    if (sec->ruta_asegurada && sec->ruta_asegurada->ruta_asegurada == ruta_asegurada->ruta_asegurada && sec->get_cv() != nullptr && sec->get_cv() != cv_seccion && cv_libre(sec->get_cv()->get_state()))
                        intempestiva = true;
                }
            }
        }
    }
    if (intempestiva) {
        log(cv_seccion->id, "ocupacion intempestiva", LOG_WARNING);
        cv_seccion->ocupacion_intempestiva = true;
        dependencias[cv_seccion->id.dependencia]->set_alarma(TipoAlarma::OV, cv_seccion, 1, true);
    }

    if (cv_libre(ev.estado_previo) && !cv_libre(ev.estado)) {
        // Determina los pines por los que se produce la ocupación
        for (Lado l : {Lado::Impar, Lado::Par}) {
            // Punto de entrada al CV en esta sección + punto de salida comprobando
            if (ev.evento && ev.evento->seccion == this->id && (ev.evento->lado != l || active_outs[l][ev.evento->pin] >= 0))
                ocupacion_outs[l] = ev.evento->pin;
            // Punto de entrada normal para la ruta + punto de salida comprobando
            else if (ruta_asegurada && !intempestiva && ((ruta_asegurada->lado && ruta_asegurada->lado == opp_lado(l)) || ruta_asegurada->outs[l] == active_outs[l][ruta_asegurada->outs[opp_lado(l)]]))
                ocupacion_outs[l] = ruta_asegurada->outs[l];
            // Punto de entrada/salida único
            else if ((!ruta_asegurada_cv || ruta_asegurada || intempestiva) && active_outs[opp_lado(l)].size() == 1)
                ocupacion_outs[l] = active_outs[opp_lado(l)].begin()->first;
        }
        if (ev.evento && ev.evento->seccion == this->id)
            lado_ocupacion = ev.evento->lado;
        else if (ruta_asegurada && !intempestiva && ruta_asegurada->lado)
            lado_ocupacion = ruta_asegurada->lado;
        else if (bloqueo_asociado && !intempestiva && bloqueo_act.estado == EstadoBloqueo::BloqueoImpar)
            lado_ocupacion = Lado::Impar;
        else if (bloqueo_asociado && !intempestiva && bloqueo_act.estado == EstadoBloqueo::BloqueoPar)
            lado_ocupacion = Lado::Par;
    } else if (cv_libre(ev.estado)) {
        ocupacion_outs = {-1, -1};
        lado_ocupacion = std::nullopt;
    }

    for (auto *pn : pns) {
        pn->message_cv(ev);
    }

    for (auto &pt : puntos_negros) {
        remota_cambio_elemento("sec", pt.seccion_causante);
    }

    remota_cambio_elemento("cv", id);
}
EstadoCanton seccion_via::get_ocupacion(seccion_via* prev, Lado dir)
{
    if (cv_seccion == nullptr || cv_libre(cv_seccion->get_state())) return EstadoCanton::Libre;
    if (cv_seccion->ocupacion_intempestiva || lado_ocupacion != dir) return EstadoCanton::Ocupado;
    auto *in_ocupacion = get_seccion_in(dir, ocupacion_outs[opp_lado(dir)]).first;
    if (in_ocupacion != prev) return EstadoCanton::Ocupado;
    return EstadoCanton::OcupadoMismoSentido;
}
señal_fundamental *seccion_via::señal_inicio(Lado lado, int pin)
{
    auto it = señales[lado].find(pin);
    if (it != señales[lado].end()) return it->second;
    return nullptr;
}
seccion_via* seccion_via::siguiente_seccion(int in, Lado &dir, bool usar_ruta_asegurada)
{
    int out;
    if (usar_ruta_asegurada) {
        if (!ruta_asegurada) return nullptr;
        if (ruta_asegurada->outs[opp_lado(dir)] >= 0 && ruta_asegurada->outs[opp_lado(dir)] != in) return nullptr;
        if (ruta_asegurada->outs[dir] < 0) out = active_outs[dir][in];
        else out = ruta_asegurada->outs[dir];
    } else {
        out = active_outs[dir][in];
    }
    if (out < 0 || out >= siguientes_secciones[dir].size()) return nullptr;
    auto &p = siguientes_secciones[dir][out];
    if (p.invertir_paridad) dir = opp_lado(dir);
    if (p.id.id == "") return nullptr;
    return secciones[p.id];
}

std::pair<seccion_via*,Lado> seccion_via::get_seccion_in(Lado dir, int pin)
{
    Lado lado = opp_lado(dir);
    auto &sigs = siguientes_secciones[lado];
    if (pin < 0 || pin >= sigs.size() || sigs[pin].id.id == "") return {nullptr, dir};
    return {secciones[sigs[pin].id],sigs[pin].invertir_paridad ? lado : dir};
}

void seccion_via::prev_secciones(seccion_via *next, Lado dir_fwd, std::vector<std::pair<seccion_via*, Lado>> &secciones, bool activas)
{
    Lado lado = opp_lado(dir_fwd);
    int out = get_out(next, dir_fwd);
    if (out < 0) return;
    auto &sig = siguientes_secciones[lado];
    for (int in=0; in<sig.size(); in++) {
        if (activas) {
            if (active_outs[dir_fwd][in] != out && (!ruta_asegurada || ruta_asegurada->outs[dir_fwd] != out))
                continue;
        } else {
            auto &s = all_outs[dir_fwd][in];
            if (s.find(out) == s.end())
                continue;
        }
        auto &p = sig[in];
        if (p.id.id == "") continue;
        secciones.push_back({::secciones[p.id], p.invertir_paridad ? lado : dir_fwd});
    }
}

int seccion_via::get_in(seccion_via* prev, Lado dir)
{
    Lado lado = opp_lado(dir);
    if (prev == nullptr && siguientes_secciones[lado].empty()) return 0;
    for (int i=0; i<siguientes_secciones[lado].size(); i++) {
        auto &p = siguientes_secciones[lado][i];
        if ((prev != nullptr && p.id == prev->id) || (i == 0 && siguientes_secciones[lado].size() == 1)) {
            return i;
        }
    }
    return -1;
}
int seccion_via::get_out(seccion_via* next, Lado dir)
{
    if (next == nullptr && siguientes_secciones[dir].empty()) return 0;
    for (int i=0; i<siguientes_secciones[dir].size(); i++) {
        auto &p = siguientes_secciones[dir][i];
        if ((next != nullptr && p.id == next->id) || (i == 0 && siguientes_secciones[dir].size() == 1)) {
            return i;
        }
    }
    return -1;
}
estado_seccion seccion_via::get_estado()
{
    estado_seccion e;
    if (ruta_asegurada) {
        estado_reserva_seccion r;
        auto *mov = ruta_asegurada->ruta_asegurada;
        r.tipo = mov->tipo;
        if (mov->es_ruta) {
            auto *rt = (ruta*)mov;
            r.destino = rt->get_destino()->id;
            r.alternativo = rt->alternativo;
        }
        r.lado = ruta_asegurada->lado;
        r.outs = ruta_asegurada->outs;
        e.reserva = r;
    } else if (bloqueo_asociado && (bloqueo_act.estado == EstadoBloqueo::BloqueoImpar || bloqueo_act.estado == EstadoBloqueo::BloqueoPar)) {
        estado_reserva_seccion r;
        r.tipo = TipoMovimiento::Itinerario;
        r.lado = bloqueo_act.estado == EstadoBloqueo::BloqueoImpar ? Lado::Impar : Lado::Par;
        r.outs = {0, 0};
        e.reserva = r;
    }
    if (cv_seccion != nullptr) {
        e.estado_cv = cv_seccion->get_state();
        e.ocupacion_intempestiva = cv_seccion->ocupacion_intempestiva;
    }
    e.bv = bloqueo_seccion;
    e.me_pendiente = me_pendiente;
    return e;
}
RemotaCV seccion_via::get_estado_remota()
{
    RemotaCV r;
    EstadoCV estado = EstadoCV::Libre;
    TipoMovimiento tipo = get_tipo_movimiento();
    auto cv_it = cvs.find(id_cv);
    if (cv_it != cvs.end()) {
        r = cv_it->second->get_estado_remota();
        estado = cv_it->second->get_state();
    } else {
        r.CV_DAT = 1;
        r.CV_ME = 0;
        r.CV_BV = 0;
        r.CV_OCUP_TIPO = 0;
        r.CV_CEJES_AV = 0;
        r.CV_CEJES_PREN = 0;
        r.CV_UC = 0;
        r.CV_NSEC = 0;
    }
    if (me_pendiente) r.CV_ME = 1;
    if (bloqueo_seccion) r.CV_BV = 1;
    r.CV_ME = me_pendiente ? 1 : 0;
    r.CV_BV = bloqueo_seccion? 1 : 0;
    if (estado > EstadoCV::Prenormalizado) r.CV_EST = 3;
    else if (tipo == TipoMovimiento::Maniobra) r.CV_EST = 2;
    else if (tipo == TipoMovimiento::Itinerario || tipo == TipoMovimiento::Rebase) r.CV_EST = 1;
    else if (estado == EstadoCV::Prenormalizado) r.CV_EST = 3;
    else r.CV_EST = 0;
    r.CV_DES = 0;
    for (auto &[n, mov] : deslizamiento) {
        if (!n->accesible) continue;
        if (mov->tipo != TipoMovimiento::Maniobra) r.CV_DES = 1;
        else if (r.CV_DES == 0) r.CV_DES = 2;
    }
    return r;
}
RemotaCVX cruzamiento::get_estado_remota()
{
    RemotaCVX r;
    TipoMovimiento tipo = get_tipo_movimiento();
    auto cv_it = cvs.find(id_cv);
    cv *cv = cv_it != cvs.end() ? cv_it->second : nullptr;
    r.CVX_DAT = 1;
    r.CVX_ME = me_pendiente || (cv != nullptr && cv->is_me_pendiente()) ? 1 : 0;
    r.CVX_BV = bloqueo_seccion || (cv != nullptr && cv->is_btv()) ? 1 : 0;
    r.CVX_OCUP_TIPO = (cv != nullptr && cv->ocupacion_intempestiva) ? 1 : 0;
    if (cv != nullptr && cv->get_state() > EstadoCV::Prenormalizado) r.CVX_EST = 3;
    else if (tipo == TipoMovimiento::Maniobra) r.CVX_EST = 2;
    else if (tipo == TipoMovimiento::Itinerario || tipo == TipoMovimiento::Rebase) r.CVX_EST = 1;
    else if (cv != nullptr && cv->get_state() == EstadoCV::Prenormalizado) r.CVX_EST = 3;
    else r.CVX_EST = 0;
    if (cv != nullptr && (cv->ocupacion_intempestiva || cv->is_averia())) r.CVX_DIR = 0;
    else if (ocupacion_outs[Lado::Impar] >= 0 && ocupacion_outs[Lado::Par] >= 0) r.CVX_DIR = ocupacion_outs[Lado::Impar] == 1 ? 2 : 1;
    else if (ruta_asegurada) r.CVX_DIR = ruta_asegurada->outs[Lado::Impar] == 1 ? 2 : 1;
    else r.CVX_DIR = 0;
    r.CVX_DES_N = 0;
    r.CVX_DES_I = 0;
    for (auto &[n, mov] : deslizamiento) {
        int in = get_in(n->prev, n->dir);
        if (in == 0) {
            if (mov->tipo != TipoMovimiento::Maniobra) r.CVX_DES_N = 1;
            else if (r.CVX_DES_N == 0) r.CVX_DES_N = 2;
        } else if (in == 1) {
            if (mov->tipo != TipoMovimiento::Maniobra) r.CVX_DES_I = 1;
            else if (r.CVX_DES_I == 0) r.CVX_DES_I = 2;
        }
    }
    if (afectada_galibo({0, 0}) || afectada_galibo({1, 1})) r.CVX_GAL = 1;
    else r.CVX_GAL = 0;
    r.CVX_CEJES_AV = (cv != nullptr && cv->is_averia()) ? 1 : 0;
    r.CVX_CEJES_PREN = cv != nullptr && cv->get_state() == EstadoCV::Prenormalizado ? 1 : 0;
    return r;
}

punto_negro::punto_negro(seccion_via *sec, const json &j) : seccion_afectada(sec)
{
    seccion_causante = id_elemento::from_default_dep(j["Id"], sec->id.dependencia);
    if (j.contains("Afectado"))
        pin_propio = {j["Afectado"]["Lado"], j["Afectado"]["Pin"]};
    if (j.contains("Causante"))
        pin_ajeno = {j["Causante"]["Lado"], j["Causante"]["Pin"]};
}
flanco::flanco(seccion_via *sec, const json &j)
{
    dir = j["Lado"];
    in = j["Pin"];
    std::set<seccion_via*> stop;
    for (auto &id : j["Límite"]) {
        stop.insert(secciones[id_elemento::from_default_dep(id, sec->id.dependencia)]);
    }
    std::map<seccion_via*, lados<int>> pos;
    if (j.contains("PosiciónAparatos")) {
        for (auto &[sec_id, jpos] : j["PosiciónAparatos"].items()) {
            pos[::secciones[id_elemento::from_default_dep(sec_id, sec->id.dependencia)]] = jpos;
        }
    }
    auto p = sec->get_seccion_in(dir, in);
    root = new nodo_flanco(sec, p.first, p.second, stop, pos);
}
nodo_flanco::nodo_flanco(seccion_via *next, seccion_via *sec, Lado dir, const std::set<seccion_via*> &stop, const std::map<seccion_via*, lados<int>> &posicion_aparatos) : next(next), seccion(sec), dir(dir)
{
    auto it = posicion_aparatos.find(sec);
    if (it != posicion_aparatos.end()) posicion = it->second;
    std::vector<std::pair<seccion_via*, Lado>> secciones;
    sec->prev_secciones(next, dir, secciones, false);
    bool end = stop.find(sec) != stop.end();
    for (auto &p : secciones) {
        if (p.first == nullptr) continue;
        if (end && stop.find(p.first) == stop.end()) continue;
        prev.push_back(new nodo_flanco(sec, p.first, p.second, stop, posicion_aparatos));
    }
}
void nodo_flanco::activar(movimiento *m)
{
    if (posicion && seccion->tipo == TipoSeccion::Aguja) {
        auto *a = (aguja*)seccion;
        auto pos = a->get_posicion(*posicion);
        if (dependencias[a->id.dependencia]->bloqueo_agujas || !a->mover(pos)) {
            a->requerir_movimiento(m, pos);
        }
    }
    for (auto &n : prev) {
        n->activar(m);
    }
}
void nodo_flanco::desactivar(movimiento *m)
{
    if (posicion && !seccion->is_asegurada(m)) seccion->liberar(m);
    for (auto &n : prev) {
        n->desactivar(m);
    }
}
bool nodo_flanco::protegido(movimiento *m)
{
    if (posicion) {
        if (seccion->get_active_out((*posicion)[opp_lado(dir)], dir) != (*posicion)[dir])
            return false;
        if (seccion->tipo == TipoSeccion::Aguja && m != nullptr) {
            auto *a = (aguja*)seccion;
            auto pos = a->get_posicion(*posicion);
            a->enclavar(m, pos);
        }
    }
    auto *cv = seccion->get_cv();
    if (cv != nullptr && cv->ocupacion_intempestiva)
        return false;
    int out = seccion->get_out(next, dir);
    for (auto &n : prev) {
        int in = seccion->get_in(n->seccion, dir);
        int out2 = seccion->get_active_out(in, dir);
        if (out != out2 && out2 >= 0)
            continue;
        if (!n->protegido(m))
            return false;
    }
    return true;
}
