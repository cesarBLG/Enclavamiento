#include "bloqueo.h"
#include "items.h"
bloqueo::bloqueo(const std::string &estacion, const json &j) : estacion(estacion), estacion_colateral(j["Colateral"]), via(j.value("Vía", "")), lado(j["Lado"]), id(estacion,estacion_colateral+via), topic("bloqueo/"+estacion+"/"+estacion_colateral+via+"/state"), topic_colateral("bloqueo/"+estacion_colateral+"/"+estacion+via+"/colateral"),
tipo(j.value("Tipo", TipoBloqueo::BAU)), bloqueo_emisor(lado == Lado::Impar ? EstadoBloqueo::BloqueoImpar : EstadoBloqueo::BloqueoPar), bloqueo_receptor(lado == Lado::Par ? EstadoBloqueo::BloqueoImpar : EstadoBloqueo::BloqueoPar)
{
    me_pendiente = false;
    if (tipo == TipoBloqueo::BAD || tipo == TipoBloqueo::BLAD) sentido_preferente = j.at("SentidoPreferente").get<Lado>();
    else if ((tipo == TipoBloqueo::BAB || tipo == TipoBloqueo::BLAB) && j.contains("SentidoPreferente")) sentido_preferente = j["SentidoPreferente"].get<Lado>();
    if (tipo == TipoBloqueo::BAD || tipo == TipoBloqueo::BLAD) estado_inicial = sentido_preferente == Lado::Impar ? EstadoBloqueo::BloqueoImpar : EstadoBloqueo::BloqueoPar;
    else estado_inicial = EstadoBloqueo::Desbloqueo;
    for (auto &cv : j["CVs"]) {
        auto *sec = secciones[id_elemento::from_default_dep(cv, estacion)];
        if (!sec->bloqueo_asociado) sec->asociar_bloqueo(id);
        cvs.push_back(sec);
    }
    int num_cve = j.value("CVsEntrada", 1);
    if (!cvs.empty()) {
        auto nxt = cvs[0]->get_seccion_in(lado, 0);
        if (nxt.first != nullptr) {
            auto *sig = nxt.first->señal_inicio(opp_lado(nxt.second), cvs[0]);
            if (sig != nullptr) señal_entrada = (señal_impl*)sig;
            if (nxt.first->get_cv() != nullptr && num_cve > 0) {
                cv_entrada = nxt.first->get_cv();
                std::vector<elemento_ruta> r;
                if (num_cve > 1) construir_cv_agujas(nxt.first, cvs[0], nxt.second, r);
            }
        }
    }
    normalizacion_escape_auto = j.value("NormalizaciónEscapeAutomática", false);
    deslizamiento_bloqueo = j.value("Deslizamiento", parametros.deslizamiento_bloqueo);

    subscribe("bloqueo/"+id_to_mqtt(id.id)+"/colateral");
}
void bloqueo::construir_cv_agujas(seccion_via *sec, seccion_via *prev, Lado dir, std::vector<elemento_ruta> &r)
{
    if (sec->get_cv() != nullptr && sec->get_cv() != cv_entrada) {
        cvs_agujas.push_back({sec, r});
        return;
    }
    std::vector<std::pair<seccion_via*,Lado>> nxt;
    sec->prev_secciones(prev, dir, nxt, false);
    for (int i=0; i<nxt.size(); i++) {
        if (i == 0) {
            r.push_back({sec, dir, lados<int>::from_directional(sec->get_in(nxt[i].first, dir), sec->get_out(prev, dir), dir)});
            construir_cv_agujas(nxt[i].first, sec, nxt[i].second, r);
        } else {
            std::vector<elemento_ruta> r2;
            r2.push_back({sec, dir, lados<int>::from_directional(sec->get_in(nxt[i].first, dir), sec->get_out(prev, dir), dir)});
            construir_cv_agujas(nxt[i].first, sec, nxt[i].second, r2);
        }
    }
}
bool bloqueo::bloqueo_permitido(bool emisor)
{
    // Condiciones para establecer bloqueo en un sentido:
    // - Sin bloqueo establecido
    // - Trayecto libre de trenes
    // - Sin escape de material
    // - No está establecido el itinerario de salida en la colateral
    // - No está establecida una maniobra de salida en la colateral incompatible con el bloqueo
    // - No está prohibido el bloqueo
    // - Si no existe posibilidad de cruce en la colateral (estación cerrada sin agujas talonables),
    //   el bloqueo debe también poder establecerse de la colateral a la estación siguiente 
    if (estado == EstadoBloqueo::Desbloqueo && colateral.estado == EstadoBloqueo::Desbloqueo && !ocupado[emisor ? opp_lado(lado) : lado] && !escape && !colateral.escape) {
        if (emisor) {
            if (colateral.ruta == TipoMovimiento::Maniobra) {
                if (colateral.maniobra_compatible <= CompatibilidadManiobra::IncompatibleBloqueo)
                    return false;
                /*if (colateral.maniobra_compatible < CompatibilidadManiobra::Compatible && dependencias[estacion]->cerrada)
                    return false;*/
            }
            return !colateral.prohibido && colateral.ruta != TipoMovimiento::Itinerario;
        } else {
            if (bloqueo_vinculado != nullptr && bloqueo_vinculado->estado != bloqueo_vinculado->bloqueo_emisor) {
                if (bloqueo_vinculado->colateral.bloqueo_siguiente || propagacion_completa)
                    return false;
                else if (bloqueo_vinculado->estado != EstadoBloqueo::Desbloqueo)
                    return false;
            }
            if (ruta == TipoMovimiento::Maniobra) {
                if (maniobra_compatible <= CompatibilidadManiobra::IncompatibleBloqueo)
                    return false;
            }
            return !prohibido && ruta != TipoMovimiento::Itinerario;
        }
    }
    return false;
}
bool bloqueo::desbloqueo_permitido(bool normalizar_escape)
{
    // Condiciones para el desbloqueo de un sentido:
    // - No está establecido el itinerario de salida
    // - El trayecto está libre de trenes
    // - No está establecido el cierre de señales por la colateral
    // - Si no existe posibilidad de cruce en la estación emisora (estación cerrada sin agujas talonables),
    //   esta estación no puede ser receptora de otro bloqueo
    if ((ruta == TipoMovimiento::Itinerario || colateral.ruta == TipoMovimiento::Itinerario) && (!normalizar_escape || !normalizacion_escape_auto)) return false;
    if (ocupado.par || ocupado.impar) return false;
    if (escape && cv_entrada != nullptr && !cv_libre(cv_entrada->get_state())) return false;
    if (tipo == TipoBloqueo::BAD || tipo == TipoBloqueo::BLAD) return false;
    if (estado == bloqueo_emisor) {
        if (bloqueo_vinculado != nullptr && (colateral.bloqueo_siguiente || bloqueo_vinculado->propagacion_completa) && (bloqueo_vinculado->estado == bloqueo_vinculado->bloqueo_receptor || bloqueo_vinculado->colateral.estado_objetivo == bloqueo_vinculado->bloqueo_receptor || bloqueo_vinculado->estado == EstadoBloqueo::SinDatos)) {
            return false;
        }
        return !colateral.cierre_señales;
    } else if (estado == bloqueo_receptor) {
        return !cierre_señales;
    }
    return true;
}
void bloqueo::send_state()
{
    bloqueo_siguiente = bloqueo_vinculado != nullptr;
    cerrada = dependencias[estacion]->cerrada;
    estado_completo.estado = estado;
    estado_completo.ocupado = ocupado.impar || ocupado.par;
    estado_completo.normalizado = is_normalizado();
    for (int i=0; i<2; i++) {
        Lado l = i == 0 ? lado : opp_lado(lado);
        estado_bloqueo_lado &e = i == 0 ? *((estado_bloqueo_lado*)this) : colateral;
        estado_bloqueo_lado &o = i == 1 ? *((estado_bloqueo_lado*)this) : colateral;
        estado_completo.actc[l] = o.actc;
        estado_completo.cierre_señales[l] = o.cierre_señales;
        estado_completo.escape[l] = e.escape;
        estado_completo.mando_estacion[l] = e.mando_estacion;
        estado_completo.maniobra_compatible[l] = e.maniobra_compatible;
        estado_completo.prohibido[l] = o.prohibido;
        estado_completo.ruta[l] = e.ruta;
        estado_completo.prioridad_itinerario[l] = e.prioridad_itinerario;
        estado_completo.estacion_cerrada[l] = e.cerrada;
        estado_completo.cerrar_salida[l] = o.cerrar_salida;
    }
    json j = *((estado_bloqueo_lado*)this);
    send_message(topic_colateral, j.dump());
    j = estado_completo;
    send_message(topic, j.dump());
    remota_cambio_elemento("blq", id);
}
void bloqueo::message_cv(const id_elemento &id, estado_cv ecv)
{
    int index = -1;
    for (int i=0; i<cvs.size(); i++) {
        if (cvs[i]->id_cv == id) {
            index = i;
            break;
        }
    }
    
    // Detección de escape de material
    if (!escape && estado != bloqueo_emisor && tipo != TipoBloqueo::BAD && tipo != TipoBloqueo::BLAD) {
        bool esc=false;
        // Liberación circuito de agujas estando ocupado el de entrada
        if (ruta == TipoMovimiento::Ninguno && ((ecv.evento && ecv.evento->lado == lado && !ecv.evento->ocupacion) || (!ecv.evento && !cv_libre(ecv.estado_previo) && cv_libre(ecv.estado))) && cv_entrada != nullptr && !cv_libre(cv_entrada->get_state()) && !cv_entrada->is_averia()) {
            for (auto &[sec, r] : cvs_agujas) {
                if (sec->get_cv()->id != id) continue;
                bool accesible = true;
                for (auto &e : r) {
                    if (!e.seccion->acceso_posible(e.outs[opp_lado(*e.dir)], e.outs[*e.dir], *e.dir, true)) {
                        accesible = false;
                        break;
                    }
                }
                if (accesible) {
                    esc = true;
                    break;
                }
            }
        }
        if ((ecv.evento && ecv.evento->lado == lado && ecv.evento->ocupacion) || (!ecv.evento && ecv.estado_previo <= EstadoCV::Prenormalizado && ecv.estado > EstadoCV::Prenormalizado && !ecv.averia)) {
            // Ocupación del circuito de entrada hacia el bloqueo
            if (cvs_agujas.empty() && cv_entrada != nullptr && id == cv_entrada->id && ecv.evento && ruta == TipoMovimiento::Ninguno) {
                esc = true;
            }
            // Ocupación del primer circuito de trayecto
            if (index == 0 && (ecv.evento || (cv_entrada != nullptr && cv_entrada->get_state() > EstadoCV::Prenormalizado && (señal_entrada == nullptr || !señal_entrada->seccion->get_ruta_asegurada() || señal_entrada->seccion->get_ruta_asegurada()->lado != señal_entrada->lado)))) {
                // No se produce escape si está establecida maniobra que incluye el CV de trayecto o en caso de ruta de entrada
                if (ruta != TipoMovimiento::Maniobra || !cvs[index]->is_asegurada()) {
                    esc = true;
                }
            }
            // Ocupación del siguiente circuito de trayecto por la maniobra
            if (index == 1 && (ecv.evento || estado_cvs[cvs[0]->id_cv.id] > EstadoCV::Prenormalizado)) {
                if (ruta == TipoMovimiento::Maniobra) {
                    esc = true;
                }
            }
        }
        if (esc && estado == EstadoBloqueo::Desbloqueo && dependencias[estacion]->cerrada && !colateral.prohibido && colateral.actc != ACTC::Denegada) esc = false;
        if (esc) {
            escape = true;
            dependencias[estacion]->set_alarma(TipoAlarma::EM, this, 1, true);
            log(this->id, "escape emisor", LOG_WARNING);
            if (index < 0) update();
        }
    }

    if (index < 0)
        return;

    EstadoCV est_cv = ecv.estado;
    EstadoCV prev_est = ecv.estado_previo;

    bool liberar = false;

    // Desbloqueo si se produce liberación del último CV de trayecto
    if (estado == bloqueo_receptor && index == 0 && cv_libre(est_cv) && !cv_libre(prev_est)
         && (prev_est != (lado == Lado::Impar ? EstadoCV::OcupadoImpar : EstadoCV::OcupadoPar))
         && (!ecv.evento || ecv.evento->lado == lado))
            liberar = true;

    // Supervisión secuencia ocupaciones
    if (supervisar_secuencia) {
        auto *sec = cvs[index];
        auto *cv = sec->get_cv();
        if (cv->ocupacion_intempestiva) cv->set_perdida_secuencia(true);
        else if (!cv_libre(ecv.estado)) cv->set_perdida_secuencia(false);
        if ((ecv.evento && !ecv.evento->ocupacion || (!ecv.evento && !cv_libre(ecv.estado_previo))) && cv_libre(ecv.estado)) {
            if (!sec->get_ruta_asegurada()) {
                auto *sec_sig = sec->num_outs(lado) == 1 ? sec->get_seccion_in(opp_lado(lado), 0).first : nullptr;
                // No comprobar el primer circuito de trayecto de la colateral si está activa la maniobra
                if ((sec_sig != nullptr && sec_sig->bloqueo_asociado) || colateral.ruta != TipoMovimiento::Maniobra) {
                    std::optional<Lado> l;
                    if (estado == EstadoBloqueo::BloqueoImpar) l = Lado::Impar;
                    else if (estado == EstadoBloqueo::BloqueoPar) l = Lado::Par;
                    if (l) {
                        sec_sig = sec->num_outs(*l) == 1 ? sec->get_seccion_in(opp_lado(*l), 0).first : nullptr;
                        if (sec_sig != nullptr && sec_sig->get_cv() != nullptr && cv_libre(sec_sig->get_cv()->get_state())) {
                            if (sec_sig->bloqueo_asociado)
                                sec_sig->get_cv()->set_perdida_secuencia(true);
                            cv->set_perdida_secuencia(true);
                        }
                    }
                }
            }
        }
    }

    estado_cvs[cvs[index]->id.id] = est_cv;
    calcular_ocupacion();

    // Gestión de bloqueo en estaciones cerradas
    if (dependencias[estacion]->cerrada) {
        // Si se ocupa el primer CV, establecer bloqueo si no lo estaba
        if (ecv.evento && ecv.evento->lado == lado && estado == EstadoBloqueo::Desbloqueo
            && cv_libre(ecv.estado_previo) && !cv_libre(ecv.estado)
            && index == 0 && bloqueo_permitido(true)) {

            estado_objetivo = bloqueo_emisor;
        }
        // Si el trayecto se libera, anular bloqueo emisor
        if (!ocupado.par && !ocupado.impar && estado == bloqueo_emisor) liberar = true;
    }

    /*estado_cantones_inicio[Lado::Impar] = EstadoCanton::Libre;
    estado_cantones_inicio[Lado::Par] = EstadoCanton::Libre;
    for (int i=0; i<cvs.size() && (i == 0 || cvs[i]->señal_inicio(Lado::Impar, 0) == nullptr); i++) {
        estado_cantones_inicio[Lado::Impar] = std::max(estado_cantones_inicio[Lado::Impar], cvs[i]->get_cv()->get_ocupacion(Lado::Impar));
    }
    for (int i=cvs.size()-1; i>= 0 && (i == cvs.size()-1 || cvs[i]->señal_inicio(Lado::Par, 0) == nullptr); i--) {
        estado_cantones_inicio[Lado::Par] = std::max(estado_cantones_inicio[Lado::Par], cvs[i]->get_cv()->get_ocupacion(Lado::Par));
    }*/

    // No liberar bloqueos con sentido preferente
    if (liberar && tipo != TipoBloqueo::BAU && tipo != TipoBloqueo::BLAU && (estado == EstadoBloqueo::BloqueoImpar ? Lado::Impar : Lado::Par) == sentido_preferente && !colateral.cerrada) liberar = false;

    // Gestionar desbloqueo
    if (liberar && desbloqueo_permitido()) estado_objetivo = EstadoBloqueo::Desbloqueo;

    // Soneria proximidad
    if (señal_entrada != nullptr) {
        auto &prox = señal_entrada->proximidad_señal.secciones_inicio_proximidad;
        if (prox.find(id) != prox.end() || (prox.empty() && index == 0)) {
            if (cv_libre(ecv.estado_previo) && !cv_libre(ecv.estado) && ((!ecv.evento  && estado == bloqueo_receptor) || (ecv.evento && ecv.evento->ocupacion && ecv.evento->lado == opp_lado(lado))) && señal_entrada != nullptr) {
                sonerias[TipoSoneria::OcupacionProximidad] = get_milliseconds();
            } else if (cv_libre(ecv.estado)) {
                sonerias.erase(TipoSoneria::OcupacionProximidad);
            }
        }
    }
    

    update();
}
void bloqueo::message_colateral(estado_bloqueo_lado colateral)
{
    if (colateral == this->colateral) return;
    if (mando_estacion.central && colateral.mando_estacion != this->colateral.mando_estacion) {
        if (!colateral.mando_estacion.central) { // Colateral a ML
            if (actc == ACTC::NoNecesaria) actc = ACTC::Concedida;
        } else if (colateral.mando_estacion.puesto == mando_estacion.puesto) { // Mismo CTC
            actc = ACTC::NoNecesaria;
        } else { // Distinto CTC
            if (actc == ACTC::NoNecesaria) actc = ACTC::Concedida;
        }
    }
    if (!this->colateral.escape && colateral.escape) {
        dependencias[estacion]->set_alarma(TipoAlarma::EM, this, 1, true);
        if (bloqueo_vinculado != nullptr && bloqueo_vinculado->propagacion_completa) {
            bloqueo_vinculado->escape = true;
            bloqueo_vinculado->update();
        }
    } else if (this->colateral.escape && !colateral.escape) {
        dependencias[estacion]->set_alarma(TipoAlarma::EM, this, 0);
    }
    if (!this->colateral.cierre_señales && colateral.cierre_señales) {
        dependencias[estacion]->set_alarma(TipoAlarma::CB, this, 1, true);
    } else if (this->colateral.cierre_señales && !colateral.cierre_señales) {
        dependencias[estacion]->set_alarma(TipoAlarma::CB, this, 0);
    }
    this->colateral = colateral;
    calcular_ocupacion();
    update();
}
void bloqueo::desvincular()
{
    if (bloqueo_vinculado != nullptr) {
        auto *blq = bloqueo_vinculado;
        bloqueo_vinculado = nullptr;
        blq->desvincular();
        this->propagacion_completa = false;
        log(this->id, "desvinculado");
        if (estado == bloqueo_emisor && desbloqueo_permitido() && dependencias[estacion]->cerrada) estado_objetivo = EstadoBloqueo::Desbloqueo;
        update();
    }
}
void bloqueo::vincular(const id_elemento &id, bool propagacion_completa)
{
    this->propagacion_completa = propagacion_completa;
    if (bloqueo_vinculado && bloqueo_vinculado->id == id) return;
    bloqueo_vinculado = bloqueos[id];
    bloqueo_vinculado->bloqueo_vinculado = this;
    log(this->id, "vinculado a "+id.id);
    update();
    bloqueo_vinculado->update();
}
bool bloqueo::normalizar()
{
    if (ocupado.impar || ocupado.par || normalizado) return false;
    for (auto *sec : cvs) {
        auto *cv = sec->get_cv();
        if (cv != nullptr && cv->is_perdida_secuencia()) {
            cv->set_perdida_secuencia(false);
        }
    }
    for (auto &[id,sig] : señal_impls) {
        if (sig->bloqueo_asociado == id && (sig->tipo == TipoSeñal::Intermedia || sig->tipo == TipoSeñal::Avanzada))
            sig->normalizar_fusion();
    }
    for (auto &[id,sig] : avanzadas) {
        if (sig->bloqueo_asociado == id)
            sig->normalizar_fusion();
    }
    update_normalizacion();
    return true;
}
void bloqueo::update()
{
    // Bloqueo sin datos
    if (colateral.estado == EstadoBloqueo::SinDatos) {
        bool cambio = estado_objetivo != estado_inicial;
        if (cambio) estado_objetivo = estado_inicial;
        // Fallo de conexión con la colateral, mantener bloqueo sin datos
        if (colateral.estado_objetivo == colateral.estado && estado != EstadoBloqueo::SinDatos) {
            estado = EstadoBloqueo::SinDatos;
            send_state();
        // Conexión con colateral recuperada, restablecer bloqueo a situación inicial
        } else if (colateral.estado_objetivo == estado_inicial && estado != estado_inicial) {
            estado = estado_inicial;
            send_state();
        } else if (cambio) {
            send_state();
        }
        return;
    }
    if (estado == EstadoBloqueo::SinDatos) {
        // Conexión con colateral recuperada, restablecer bloqueo a situación inicial
        if (colateral.estado == estado_inicial) {
            estado = estado_inicial;
            send_state();
        } else {
            return;
        }
    }
    // Cambio de estado de bloqueo en la colateral, hacer coincidir el estado de ambas
    if (estado_objetivo != estado && colateral.estado == estado_objetivo) {
        estado = colateral.estado;
        if (estado == EstadoBloqueo::Desbloqueo) {
            log(id, "desbloqueo", LOG_DEBUG);
        } else if (estado == bloqueo_emisor) {
            log(id, "establecido emisor", LOG_DEBUG);
            if (bloqueo_vinculado != nullptr) bloqueo_vinculado->update();
        } else {
            log(id, "establecido receptor por discrepancia", LOG_DEBUG);
        }
    // Estación colateral reporta un estado erróneo
    } else if (colateral.estado != estado && colateral.estado_objetivo == colateral.estado) {
        estado = EstadoBloqueo::SinDatos;
        estado_objetivo = EstadoBloqueo::Desbloqueo;
        log(id, "discrepancia con colateral, estado inconsistente", LOG_DEBUG);
        send_state();
        return;
    }
    if (estado_objetivo != estado && estado_objetivo == EstadoBloqueo::Desbloqueo && !desbloqueo_permitido()) {
        estado_objetivo = estado;
        log(id, "anulación cancelada, desbloqueo no posible", LOG_DEBUG);
    }
    if (estado_objetivo != estado && estado_objetivo == bloqueo_emisor && !bloqueo_permitido(true)) {
        estado_objetivo = estado;
        log(id, "solicitud cancelada, bloqueo no posible", LOG_DEBUG);
    }
    if (colateral.escape && (bloqueo_vinculado == nullptr || !bloqueo_vinculado->escape) && (dependencias[estacion]->cerrada || normalizacion_escape_auto)) {
        normalizar_escape = true;
    }
    if (normalizar_escape && (!colateral.escape || !desbloqueo_permitido(true))) {
        normalizar_escape = false;
    }
    if (colateral.normalizar_escape && escape && desbloqueo_permitido(true)) {
        escape = false;
        dependencias[estacion]->set_alarma(TipoAlarma::EM, this, 0);
        log(id, "escape emisor normalizado", LOG_INFO);
        if (bloqueo_vinculado != nullptr && propagacion_completa) {
            bloqueo_vinculado->normalizar_escape = true;
            bloqueo_vinculado->update();
        }
    }
    update_normalizacion();
    // Gestionar petición de bloqueo por la estación colateral
    if (colateral.estado_objetivo != estado) {
        if (colateral.estado_objetivo == EstadoBloqueo::Desbloqueo) {
            // Conceder desbloqueo
            if (desbloqueo_permitido()) {
                auto prev_estado = estado;
                estado = estado_objetivo = EstadoBloqueo::Desbloqueo;
                if (prev_estado == bloqueo_receptor && bloqueo_vinculado != nullptr) {
                    if (propagacion_completa && bloqueo_vinculado->estado == bloqueo_vinculado->bloqueo_emisor && bloqueo_vinculado->desbloqueo_permitido())
                        bloqueo_vinculado->estado_objetivo = EstadoBloqueo::Desbloqueo;
                    bloqueo_vinculado->update();
                }
            }
        } else if (colateral.estado_objetivo == bloqueo_receptor) {
            // Conceder bloqueo a colateral
            if (bloqueo_permitido(false)) {
                estado = estado_objetivo = bloqueo_receptor;
                log(id, "bloqueo receptor", LOG_DEBUG);
                sonerias[TipoSoneria::EstablecimientoBloqueo] = get_milliseconds();
            } else if (bloqueo_vinculado != nullptr && bloqueo_vinculado->bloqueo_permitido(true)) {
                bloqueo_vinculado->update();
            }
        // Colateral solicita un estado inconsistente
        } else {
            estado = EstadoBloqueo::SinDatos;
            estado_objetivo = EstadoBloqueo::Desbloqueo;
            log(id, "discrepancia con colateral, solicita estado no permitido", LOG_DEBUG);
            send_state();
            return;
        }
    }
    // Solicitar bloqueo si:
    // - Está establecido un itinerario de salida
    // - Si el bloqueo vinculado está solicitado en sentido receptor, si hay propagación completa
    //   Si no hay propagación, permite hacer maniobras en la colateral deteniendo el tren en esta estación,
    //   aunque se impide el bloqueo receptor en esta estación
    if ((ruta == TipoMovimiento::Itinerario || (bloqueo_vinculado != nullptr && bloqueo_vinculado->colateral.estado_objetivo == bloqueo_vinculado->bloqueo_receptor && (colateral.bloqueo_siguiente || bloqueo_vinculado->propagacion_completa))) && bloqueo_permitido(true)) {
        estado_objetivo = bloqueo_emisor;
    }
    if (bloqueo_vinculado != nullptr) {
        if (dependencias[estacion]->cerrada) {
            if (estado == bloqueo_receptor && bloqueo_vinculado->estado == bloqueo_vinculado->bloqueo_emisor) cierre_señales = bloqueo_vinculado->colateral.cierre_señales;
            prohibido = bloqueo_vinculado->colateral.prohibido;
        }
    }
    send_state();
}
void bloqueo::update_normalizacion()
{
    if (colateral.normalizar_bloqueo) {
        normalizar();
        return;
    }

    bool normalizado = true;
    for (auto *sec : cvs) {
        auto *cv = sec->get_cv();
        if (cv != nullptr && cv->is_perdida_secuencia()) {
            normalizado = false;
            break;
        }
    }
    if (normalizado && (ocupado.par || ocupado.impar) && !is_normalizado()) normalizado = false;
    for (auto &[id,sig] : señal_impls) {
        if (sig->bloqueo_asociado == id && (sig->tipo == TipoSeñal::Intermedia || sig->tipo == TipoSeñal::Avanzada) && sig->is_fundida()) {
            normalizado = false;
            break;
        }
    }
    for (auto &[id,sig] : avanzadas) {
        if (sig->bloqueo_asociado == id && sig->is_fundida()) {
            normalizado = false;
            break;
        }
    }

    if (this->normalizado != normalizado) {
        this->normalizado = normalizado;
        if (colateral.normalizado == normalizado) {
            if (normalizado) log(this->id, "normalizado");
            else log(this->id, "no normalizado");
        }
    }
    dependencias[id.dependencia]->set_alarma(TipoAlarma::NB, this, is_normalizado() ? 0 : 2, true);

    if (normalizar_bloqueo && normalizado)
        normalizar_bloqueo = false;
}
