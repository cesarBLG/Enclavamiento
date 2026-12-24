#include "signal.h"
#include "ruta.h"
#include "items.h"
señal::señal(const id_elemento &id, const json &j, ClaseSeñal clase_defecto) : id(id), clase(j.value("Clase", clase_defecto)), lado(j["Lado"]), pin(j.value("Pin", 0)), seccion(secciones[id_elemento::from_default_dep(j["Sección"], id.dependencia)])
{
    seccion->vincular_señal(this, lado, pin, clase);
}
señal_fundamental::señal_fundamental(const id_elemento &id, const json &j, ClaseSeñal clase_defecto) : señal(id, j, j.value("ERTMS", false) ? ClaseSeñal::Virtual : clase_defecto), tipo(j["Tipo"]), bloqueo_asociado(j.contains("Bloqueo") ? std::optional<id_elemento>(id_elemento(j["Bloqueo"])) : std::nullopt)
{
}
señal_fundamental_impl::señal_fundamental_impl(const id_elemento &id, const json &j, ClaseSeñal clase_defecto) : señal_fundamental(id, j, clase_defecto), topic("signal/"+id_to_mqtt(id.id)+"/state")
{
    if (j.contains("AspectoAnteriorSeñal")) {
        for (auto &[asp1, asp2] : j["AspectoAnteriorSeñal"].items()) {
            aspectos_maximos_anterior_señal[id_elemento()][json(asp1)] = (aspecto_extendido)asp2;
        }
    }
    if (aspectos_maximos_anterior_señal.empty())
        aspectos_maximos_anterior_señal[id_elemento()] = {};
    for (auto &[id, asps] : aspectos_maximos_anterior_señal) {
        if (tipo == TipoSeñal::Retroceso && asps.empty()) {
            asps[aspecto_extendido(Aspecto::Parada)] = Aspecto::Parada;
            asps[aspecto_extendido(Aspecto::RebaseAutorizado)] = Aspecto::RebaseAutorizado;
            asps[aspecto_extendido(Aspecto::IndicadoraDesviada)] = Aspecto::ViaLibre;
        } else {
            if (asps.empty())
                asps[aspecto_extendido(clase == ClaseSeñal::Virtual ? Aspecto::ParadaSelectivaDestellos : Aspecto::ParadaDiferida)] = Aspecto::ViaLibre;
            if (asps.upper_bound(aspecto_extendido(Aspecto::Parada)) == asps.begin()) {
                asps[aspecto_extendido(Aspecto::Parada)] = clase == ClaseSeñal::Virtual ? Aspecto::ParadaSelectiva : Aspecto::AnuncioParada;
            }
        }
    }
    if (j.contains("Aspectos")) aspectos_disponibles = j["Aspectos"].get<std::set<Aspecto>>();
    pajarita = j.value("Pajarita", 30);
    velocidad_tramo = j.value("VelocidadTramo", 200);
    if (j.contains("AspectosPantalla")) aspectos_pantalla = j["AspectosPantalla"];
    for (int i=0; i<aspectos_pantalla.size(); i++) {
        if (estado_pantalla.size() <= i) estado_pantalla.push_back(EstadoFocoSeñal::Apagado);
    }

    if (j.contains("Focos")) {
        std::string focos = j["Focos"];
        for (int i=0; i<focos.size(); i++) {
            char next = (i+1<focos.size() ? focos[i+1] : ' ');
            switch(focos[i]) {
                case 'V':
                    estado_foco_señal[FocoSeñal::V] = EstadoFocoSeñal::Apagado;
                    break;
                case 'R':
                    estado_foco_señal[FocoSeñal::R] = EstadoFocoSeñal::Apagado;
                    break;
                case 'A':
                    if (next == 'z') {
                        estado_foco_señal[FocoSeñal::Az] = EstadoFocoSeñal::Apagado;
                        i++;
                    } else {
                        estado_foco_señal[FocoSeñal::A] = EstadoFocoSeñal::Apagado;
                    }
                    break;
                case 'B':
                    if (next == 'h') {
                        estado_foco_señal[FocoSeñal::Bh] = EstadoFocoSeñal::Apagado;
                        i++;
                    } else if (next == 'v') {
                        estado_foco_señal[FocoSeñal::Bv] = EstadoFocoSeñal::Apagado;
                        i++;
                    } else if (next == 'c') {
                        estado_foco_señal[FocoSeñal::Bc] = EstadoFocoSeñal::Apagado;
                        i++;
                    } else {
                        estado_foco_señal[FocoSeñal::Bh] = EstadoFocoSeñal::Apagado;
                    }
                    break;
            }
        }
    }
    combinaciones_focos = parametros.combinaciones_focos;
    deteccion_fusion_fria = j.value("DetecciónFusiónFría", true);

    if (aspectos_disponibles.empty()) {
        if (clase == ClaseSeñal::Avanzada) {
            aspectos_disponibles.insert(Aspecto::ParadaDiferida);
            aspectos_disponibles.insert(Aspecto::ViaLibre);
            aspectos_disponibles.insert(Aspecto::ViaLibreCondicional);
            aspectos_disponibles.insert(Aspecto::PreanuncioParada);
            aspectos_disponibles.insert(Aspecto::AnuncioPrecaucion);
            aspectos_disponibles.insert(Aspecto::AnuncioParada);
            if (!aspectos_pantalla.empty()) aspectos_disponibles.insert(Aspecto::PreanuncioParada);
        } else if (tipo == TipoSeñal::Maniobra || tipo == TipoSeñal::Retroceso) {
            aspectos_disponibles.insert(Aspecto::IndicadoraDesviada);
            aspectos_disponibles.insert(Aspecto::IndicadoraDirecta);
            aspectos_disponibles.insert(Aspecto::MovimientoAutorizado);
            aspectos_disponibles.insert(Aspecto::Parada);
            aspectos_disponibles.insert(Aspecto::RebaseAutorizado);
        } else {
            if (tipo == TipoSeñal::Entrada || tipo == TipoSeñal::Salida) {
                aspectos_disponibles.insert(Aspecto::RebaseAutorizadoDestellos);
                aspectos_disponibles.insert(Aspecto::RebaseAutorizado);
            }
            if (tipo == TipoSeñal::Avanzada) {
                aspectos_disponibles.insert(Aspecto::ParadaDiferida);
            }
            aspectos_disponibles.insert(Aspecto::ViaLibre);
            aspectos_disponibles.insert(Aspecto::ViaLibreCondicional);
            aspectos_disponibles.insert(Aspecto::AnuncioPrecaucion);
            aspectos_disponibles.insert(Aspecto::AnuncioParada);
            aspectos_disponibles.insert(Aspecto::Precaucion);
            aspectos_disponibles.insert(Aspecto::ParadaSelectivaDestellos);
            aspectos_disponibles.insert(Aspecto::ParadaSelectiva);
            aspectos_disponibles.insert(Aspecto::Parada);
            if (!aspectos_pantalla.empty()) aspectos_disponibles.insert(Aspecto::PreanuncioParada);
        }
    }
    if (!estado_foco_señal.empty()) {
        for (auto it = aspectos_disponibles.begin(); it != aspectos_disponibles.end();) {
            Aspecto asp = *it;
            auto it2 = combinaciones_focos.find(*it);
            if (it2 == combinaciones_focos.end()) {
                it = aspectos_disponibles.erase(it);
                continue;
            }
            bool aspecto_posible = false;
            for (auto &comb : it2->second) {
                bool foco_disponible = true;
                for (auto &[foco, _] : comb) {
                    if (!estado_foco_señal.contains(foco)) {
                        foco_disponible = false;
                        break;
                    }
                }
                if (foco_disponible) {
                    aspecto_posible = true;
                    break;
                }
            }
            if (!aspecto_posible) it = aspectos_disponibles.erase(it);
            else it++;
        }
    }
    subscribe("signal/"+id_to_mqtt(id.id)+"/field_state");
}
señal_impl::señal_impl(const id_elemento &id, const json &j) : señal_fundamental_impl(id, j), seccion_prev(seccion->get_seccion_in(lado, pin).first), lado_prev(seccion->get_seccion_in(lado, pin).second), topic_inicio("signal/"+id_to_mqtt(id.id)+"/inicio")
{
    if (j.contains("AspectoCanton")) {
        for (auto &[est, asp] : j["AspectoCanton"].items()) {
            aspecto_maximo_ocupacion[json(est)] = (aspecto_extendido)asp;
        }
    }
    if (aspecto_maximo_ocupacion.empty())
        aspecto_maximo_ocupacion[EstadoCanton::Libre] = tipo == TipoSeñal::Maniobra ? Aspecto::MovimientoAutorizado : (tipo == TipoSeñal::Retroceso ? Aspecto::IndicadoraDirecta : Aspecto::ViaLibre);

    std::set<id_elemento> inicio_proximidad;
    if (j.contains("InicioProximidad")) {
        for (auto &jprox : j["InicioProximidad"]) {
            inicio_proximidad.insert(id_elemento::from_default_dep(jprox.get<std::string>(), id.dependencia));
        }
    }
    proximidad_señal = proximidad(this, inicio_proximidad);
    proximidad_señal.forzar_zona_2 = j.value("ForzarZona2Proximidad", true);
    // Itinerarios a vía de apartado y vuelta a vía general: por cada señal
    // siguiente, posiciones de aparatos con las que se vuelve a la vía directa
    if (j.contains("Bañeras")) {
        for (auto &[id_sig, jrutas] : j["Bañeras"].items()) {
            auto &rutas = bañeras[id_elemento::from_default_dep(id_sig, id.dependencia)];
            for (auto &jruta : jrutas) {
                std::vector<elemento_bañera> ruta;
                bool valida = true;
                for (auto &jel : jruta) {
                    auto it = secciones.find(id_elemento::from_default_dep(jel["Sección"], id.dependencia));
                    if (it == secciones.end()) {
                        valida = false;
                        break;
                    }
                    ruta.push_back({it->second, jel["Pines"].get<lados<int>>(), jel["Lado"].get<Lado>()});
                }
                if (valida) rutas.push_back(ruta);
            }
        }
    }
    if (j.contains("Deslizamiento")) {
        auto *d = new ruta_deslizamiento(this, j["Deslizamiento"]);
        deslizamientos[TipoMovimiento::Itinerario] = d;
        deslizamientos[TipoMovimiento::Maniobra] = d;
    }

    espaciado_apertura = j.value("EspaciadoApertura", 0)*1000;

    ruta_necesaria = j.value("RutaNecesaria", tipo != TipoSeñal::Intermedia && tipo != TipoSeñal::Avanzada);
    cierre_stick = j.value("CierreStick", true);
    itinerarios_desviada = j.value("ItinerariosDesviada", false);
    clear_request = !ruta_necesaria;
    aprec_anterior = parametros.aprec_anterior;
    aspecto_desviada = tipo == TipoSeñal::Retroceso ? Aspecto::IndicadoraDesviada : parametros.aspecto_desviada;

    subscribe("signal/"+id_to_mqtt(id.id)+"/rec_aprec");
}
señal_avanzada_sin_parada::señal_avanzada_sin_parada(const id_elemento &id, const json &j) : señal_fundamental_impl(id, j, ClaseSeñal::Avanzada)
{
    aspecto_minimo = j.value("AspectoMínimo", Aspecto::AnuncioParada);
}
void señal_impl::determinar_aspecto()
{
    auto prev_aspecto = aspecto;
    seccion_via* sec_act = seccion;
    seccion_via* sec_prv = seccion_prev;
    Lado dir = lado;
    Lado dir_prev = lado_prev;
    EstadoCanton canton = EstadoCanton::Libre;
    // Señal siguiente, a continuación del canton
    sig_señal = nullptr;
    sig_señal_focos = nullptr;
    // Condiciones que provocan el cierre de señal
    bool cerrar = false;
    bool cerrar_sl = false;
    // Condiciones que impiden abrir la señal, pero no la cierran si estaba abierta
    bool prohibir_abrir = false;
    // Ruta a desviada
    velocidad_agujas agujas = velocidad_agujas::max();
    // Nombre del bloqueo asociado
    std::optional<id_elemento> bloq_id = bloqueo_asociado;
    bool salida_trayecto = (tipo == TipoSeñal::Salida || tipo == TipoSeñal::Entrada) && bloq_id;
    if (ruta_activa != nullptr && ruta_activa->es_ruta && ((ruta*)ruta_activa)->bloqueo_salida) {
        auto &señales = ruta_activa->get_señales();
        if (señales.empty() || señales.back() == this) {
            if (!bloq_id) bloq_id = ((ruta*)ruta_activa)->bloqueo_salida;
            salida_trayecto = true;
        }
    }
    if (ruta_activa != nullptr && ruta_activa->es_ruta && !((ruta*)ruta_activa)->deslizamiento_asegurado())
        cerrar = true;
    // Comprobamos todos los CVs hasta la señal siguiente o fin de movimiento
    while (sec_act != nullptr && sig_señal == nullptr) {
        bool seccion_asegurada = ruta_activa != nullptr && sec_act->is_asegurada(ruta_activa);
        if (!seccion_asegurada && ruta_activa != nullptr && ruta_activa->tipo == TipoMovimiento::Maniobra) {
            break;
        }
        EstadoCanton sec_ocup = sec_act->get_ocupacion(sec_prv, dir);
        canton = std::max(sec_ocup, canton);
        if (sec_act->get_cv() != nullptr && sec_act->get_cv()->is_btv()) prohibir_abrir = true;
        if (sec_act->get_cv() != nullptr && sec_act->get_cv()->is_perdida_secuencia()) cerrar = true;
        dir_prev = dir;
        seccion_via *next = sec_act->siguiente_seccion(sec_prv, dir);
        for (auto *pn : sec_act->pns) {
            if (!pn->is_protegido()) {
                if (pn->get_tipo(dir_prev) != TipoPN::Automatico)
                    cerrar = true;
            }
        }
        if ((sec_prv != nullptr && !sec_act->transitable(sec_prv, dir_prev)) || (sec_prv == nullptr && !sec_act->transitable(pin, dir_prev)))
            cerrar = true;
        if (seccion_asegurada) {
            if (ruta_activa->get_ocupacion_maxima_secciones().find(sec_act)->second < sec_ocup) {
                if (ruta_activa->tipo != TipoMovimiento::Maniobra || (sec_ocup == EstadoCanton::Ocupado && sec_act->get_cv()->ocupacion_intempestiva))
                    cerrar = true;
                else
                    prohibir_abrir = true;
            }
            if (sec_act->is_bloqueo_seccion())
                prohibir_abrir = true;
        }
        for (auto &[d, r] : sec_act->get_deslizamiento()) {
            if (!d->asegurado && !d->acceso_impedido)
                cerrar_sl = true;
        }
        if (sec_act->is_asegurada() && !seccion_asegurada) cerrar = true;
        if (sec_act->bloqueo_asociado) {
            if (!bloq_id) bloq_id = sec_act->bloqueo_asociado;
            if (tipo == TipoSeñal::Salida || tipo == TipoSeñal::Entrada) salida_trayecto = true;
        }
        agujas.update(sec_act->get_velocidad_agujas(lados<int>::from_directional(sec_act->get_in(sec_prv, dir), sec_act->get_out(next, dir), dir)));

        if (sig_señal_focos == nullptr) {
            auto &avs = sec_act->lista_señales(lado, pin, ClaseSeñal::Avanzada);
            if (!avs.empty()) sig_señal_focos = (señal_fundamental*)avs[0];
        }

        sec_prv = sec_act;
        sec_act = next;
        if (sec_act == seccion) break;
        if (sec_act != nullptr) sig_señal = sec_act->señal_inicio(dir, sec_prv);
    }
    bool sig_señal_es_focos = sig_señal != sig_señal_focos;
    if (sig_señal != nullptr && sig_señal_focos == nullptr) {
        sig_señal_es_focos = false;
        auto it = señales.find(sig_señal->id_señal_focos);
        if (it != señales.end()) sig_señal_focos = it->second;
        else if (sig_señal->id_señal_focos.id == "") sig_señal_focos = sig_señal;
    }
    aspecto_extendido aspecto_requerido_siguiente;
    if (sig_señal == nullptr && sig_señal_focos == nullptr) {
        aspecto_requerido_siguiente = sec_prv != nullptr && sec_prv->is_trayecto() ? Aspecto::ViaLibre : Aspecto::AnuncioParada;
    } else {
        aspecto_requerido_siguiente = Aspecto::ViaLibre;
        if (sig_señal != nullptr && !sig_señal_es_focos)
            aspecto_requerido_siguiente = std::min(aspecto_requerido_siguiente, sig_señal->aspecto_maximo_anterior_señal);
        if (sig_señal_focos != nullptr && sig_señal_es_focos)
            aspecto_requerido_siguiente = std::min(aspecto_requerido_siguiente, sig_señal_focos->aspecto_maximo_anterior_señal);
    }
    // Condiciones que provocan el cierre de la señal en ruta de itinerario
    bool cerrar_itinerario = false;
    // Condiciones que impiden la apertura de señal en itinerario, pero no la cierran si estaba abierta
    bool prohibir_abrir_itinerario = false;
    if (bloq_id) {
        bloqueo_asociado_obj = bloqueos[*bloq_id];
        auto bloqueo_act = bloqueo_asociado_obj->get_estado();
        TipoMovimiento tipo_opp = bloqueo_act.ruta[opp_lado(dir)];
        // Cerrar señales intermedias y de salida si falla comunicación con colateral
        cerrar |= bloqueo_act.estado == EstadoBloqueo::SinDatos;
        // Cerrar señal avanzada si está establecido el itinerario o maniobra de salida
        cerrar |= (tipo_opp == TipoMovimiento::Itinerario || (tipo_opp == TipoMovimiento::Maniobra && bloqueo_asociado_obj->deslizamiento_bloqueo)) && tipo == TipoSeñal::Avanzada;
        // Cerrar señales intermedias y de salida si hay escape de material en sentido contrario
        cerrar |= bloqueo_act.escape[opp_lado(dir)];
        // Impedir maniobra de salida en caso de escape de material propio, salvo que la maniobra sea compatible con bloqueo receptor
        cerrar |= bloqueo_act.escape[lado] && ruta_activa != nullptr && (ruta_activa->maniobra_compatible <= CompatibilidadManiobra::IncompatibleBloqueo || ruta_activa->tipo != TipoMovimiento::Maniobra);
        // Cerrar maniobra de salida si no se pueden hacer maniobras simultáneas en ambas estaciones
        cerrar |= tipo_opp == TipoMovimiento::Maniobra && (bloqueo_act.maniobra_compatible[opp_lado(dir)] == CompatibilidadManiobra::Incompatible || bloqueo_act.maniobra_compatible[opp_lado(dir)] == CompatibilidadManiobra::IncompatibleMovimiento);
        // Cerrar señales intermedias y de salida si se establece el cierre de señales de bloqueo
        cerrar |= bloqueo_act.cierre_señales[dir];
        // Cerrar señales intermedias y de salida si no está establecido el bloqueo en ese sentido
        // Permitir apertura en desbloqueo de la señal de salida en estaciones cerradas
        // Las señales avanzadas abren según el aspecto de la señal de entrada
        // Las pantallas virtuales no abren sin bloqueo establecido, pero la condición de cierre se establece más adelante
        cerrar_itinerario |= bloqueo_act.estado != (dir == Lado::Impar ? EstadoBloqueo::BloqueoImpar : EstadoBloqueo::BloqueoPar) && tipo != TipoSeñal::Avanzada && clase != ClaseSeñal::Virtual && (tipo == TipoSeñal::Intermedia || !abierta_desbloqueo || (bloqueo_act.estado != EstadoBloqueo::Desbloqueo && !abierta_bloqueo_receptor) || tipo_opp == TipoMovimiento::Itinerario);
        // No permitir apertura señal de salida hasta que la colateral indique que su señal de salida está cerrada
        cerrar_itinerario |= salida_trayecto && !abierta_desbloqueo && bloqueo_act.cerrar_salida[dir];
        // Cerrar el itinerario de salida si la estación colateral está realizando maniobras,
        // y no hay señales intermedias suficientes que puedan proteger la maniobra
        cerrar_itinerario |= tipo_opp == TipoMovimiento::Maniobra && bloqueo_act.maniobra_compatible[opp_lado(dir)] < CompatibilidadManiobra::Compatible;
        // No permitir la apertura en itinerario de la señal de salida con bloqueo prohibido o A/CTC denegada
        prohibir_abrir_itinerario |= salida_trayecto && (bloqueo_act.prohibido[dir] || bloqueo_act.actc[dir] == ACTC::Denegada || (!ruta_necesaria && bloqueo_act.prioridad_itinerario[dir] < bloqueo_act.prioridad_itinerario[opp_lado(dir)]));
        // Requerir foco rojo luciendo en señal de entrada y avanzada para apertura de señal en maniobra
        if (ruta_activa != nullptr && ruta_activa->tipo == TipoMovimiento::Maniobra && bloqueo_asociado_obj->deslizamiento_bloqueo && bloqueo_act.estado != (dir == Lado::Impar ? EstadoBloqueo::BloqueoImpar : EstadoBloqueo::BloqueoPar)) {
            seccion_via *sec = sec_prv;
            Lado l = dir_prev;
            while (sec != nullptr && (sec_act == nullptr || sec_act->is_trayecto())) {
                auto *señal = sec->señal_inicio(opp_lado(l), 0);
                if (señal != nullptr) {
                    if (señal->aspecto != Aspecto::Parada || !señal->aspecto_campo_reconocido) {
                        cerrar = true;
                        break;
                    }
                    if (señal->tipo == TipoSeñal::Avanzada)
                        break;
                }
                sec = sec->siguiente_seccion(sec, l);
                if (sec == nullptr || !sec->is_trayecto()) break;
            }
        }
    } else {
        bloqueo_asociado_obj = nullptr;
    }
    // Cerrar señal si el CV de señal se ha ocupado recientemente
    cv *cv_inicio = get_cv_inicio();
    if (cv_inicio != nullptr && !cv_libre(cv_inicio->get_state()) && ultimo_paso != 0 && get_milliseconds() - ultimo_paso < espaciado_apertura)
        cerrar_itinerario = true;

    if (sig_señal != nullptr) agujas.update(sig_señal->desviada_propagada);

    bool depende_sig_señal = false;
    // Señal en parada si
    // - No se permite la apertura y no había abierto previamente
    // - Las condiciones no permiten mantener abierta la señal
    // - Se ha mandado el cierre de señal
    // - La señal es de inicio de ruta y la ruta no está asegurada o está en proceso de disolución
    if ((prohibir_abrir && prev_aspecto <= Aspecto::Parada) || 
        cerrar || !clear_request || aspecto_bloqueado <= Aspecto::Parada ||
        (ruta_necesaria && (ruta_activa == nullptr || !ruta_activa->is_formada()))) {
        aspecto = Aspecto::Parada;
    } else if (aspecto_requerido_siguiente <= Aspecto::Parada) {
        aspecto = Aspecto::Parada;
        depende_sig_señal = true;
    } else if (ruta_activa != nullptr && ruta_activa->tipo == TipoMovimiento::Maniobra) {
        aspecto = Aspecto::RebaseAutorizado;
    // Señal en parada si no se cumplen las condiciones para apertura en itinerario
    } else if (cerrar_itinerario || (prohibir_abrir_itinerario && (prev_aspecto <= Aspecto::Parada || !ruta_necesaria))) {
        aspecto = Aspecto::Parada;
    } else if (aspecto_requerido_siguiente <= Aspecto::RebaseAutorizado) {
        aspecto = Aspecto::Parada;
        depende_sig_señal = true;
    } else {
        // Permitir o no la apertura con cantón ocupado en el mismo sentido, o en prenormalización
        // En rebase, abrir señal incluso con cantón ocupado
        bool rebase = ruta_activa != nullptr && ruta_activa->tipo == TipoMovimiento::Rebase;
        auto it = aspecto_maximo_ocupacion.lower_bound(rebase ? EstadoCanton::Libre : canton);
        aspecto = it == aspecto_maximo_ocupacion.end() ? aspecto_extendido(Aspecto::Parada) : it->second;
        if (rebase && aspecto > Aspecto::RebaseAutorizadoDestellos) aspecto = Aspecto::RebaseAutorizadoDestellos;
        // Itinerarios ERTMS pueden abrir como máximo en parada selectiva
        if (((ruta_activa != nullptr && ruta_activa->es_ruta && ((ruta*)ruta_activa)->ertms) || cerrar_sl) && aspecto > Aspecto::ParadaSelectivaDestellos) aspecto = Aspecto::ParadaSelectivaDestellos;
        // Aspecto máximo permitido para cumplir las órdenes de la señal siguiente
        aspecto = std::min(aspecto, aspecto_requerido_siguiente);
        // Itinerarios por vía desviada
        if (agujas.velocidad < velocidad_tramo) {
            bool fin_itinerario;
            if (ruta_fin != nullptr && (ruta_fin->tipo == TipoMovimiento::Maniobra || ruta_fin->tipo == TipoMovimiento::Rebase))
                fin_itinerario = false;
            else if (ruta_fin == nullptr && (seccion_prev == nullptr || !seccion_prev->is_trayecto()))
                fin_itinerario = false;
            else
                fin_itinerario = true;
            aspecto_extendido aspecto_ext_desviada = {aspecto_desviada, agujas};
            while (aspecto > aspecto_ext_desviada) {
                bool posible = true;
                if (!aprec_anterior) {
                    if (!itinerarios_desviada)
                        posible = false;
                } else if (itinerarios_desviada) {
                    // Señal en vía de apartado desde la que todos los itinerarios existentes son a vía desviada
                    bool req_aprec_reconocido = true;
                    if (ruta_fin != nullptr && ruta_fin->es_ruta) {
                        auto &sigs = ruta_fin->get_señales();
                        for (int i=sigs.size() - 1; i>=0; i--) {
                            if (sigs[i]->tipo == TipoSeñal::Retroceso || sigs[i]->tipo == TipoSeñal::Maniobra || clase == ClaseSeñal::Virtual)
                                continue;
                            // Itinerario a desviada con un itinerario desde una vía general
                            if (sigs[i]->bañeras.contains(id))
                                req_aprec_reconocido = false;
                            break;
                        }
                    }
                    if (req_aprec_reconocido) {
                        if (!is_aspecto_disponible(aspecto_extendido(aspecto_desviada)) && !is_aspecto_disponible(aspecto_ext_desviada)) {
                            // Itinerarios sin anuncio de parada: abrir sin esperar al reconocimiento
                            if (ruta_fin && (aprec_anterior_reconocido == ReconocimientoAnuncioPrecaucion::Inactivo || aprec_anterior_reconocido == ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento))
                                posible = false;
                        } else {
                            if ((ruta_fin && aprec_anterior_reconocido != ReconocimientoAnuncioPrecaucion::Reconocido) || aprec_anterior_reconocido == ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento)
                                posible = false;
                        }
                    }
                } else {
                    // Itinerarios a vía de apartado y vuelta a vía general
                    if (sig_señal_focos != nullptr) {
                        auto it = bañeras.find(sig_señal_focos->id);
                        if (it != bañeras.end()) {
                            for (auto &rutas : it->second) {
                                bool aligned = true;
                                for (auto &el : rutas) {
                                    if (el.seccion->get_active_out(el.outs[opp_lado(el.dir)], el.dir) != el.outs[el.dir]) {
                                        aligned = false;
                                        break;
                                    }
                                }
                                if (aligned) {
                                    posible = false;
                                    break;
                                }
                            }
                        }
                    }
                    // Resto de casos
                    if (aspecto == Aspecto::AnuncioPrecaucion) {
                        if ((fin_itinerario && aprec_anterior_reconocido != ReconocimientoAnuncioPrecaucion::Reconocido) || aprec_anterior_reconocido == ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento)
                            posible = false;
                        if (agujas.velocidad < aspecto.velocidad.velocidad)
                            posible = false;
                    } else if (aspecto == Aspecto::PreanuncioParada) {
                        if (!fin_itinerario || aprec_anterior_reconocido != ReconocimientoAnuncioPrecaucion::Reconocido)
                            posible = false;
                        if (agujas.velocidad < aspecto.velocidad.velocidad)
                            posible = false;
                    } else {
                        posible = false;
                    }
                }
                if (posible) break;
                auto asp = get_aspecto_degradado(aspecto);
                if (asp < aspecto_ext_desviada || asp == aspecto) {
                    aspecto = aspecto_ext_desviada;
                    break;
                }
                aspecto = asp;
            }
        }
    }
    if (aspecto > aspecto_bloqueado) aspecto = aspecto_bloqueado;

    while (!is_aspecto_disponible(aspecto)) {
        auto asp = get_aspecto_degradado(aspecto);
        if (asp == aspecto)
            break;
        aspecto = asp;
    }

    determinar_focos();

    // Requerir pantallas virtuales en parada sin bloqueo establecido
    // Se define variable aspecto_virtual para determinar el aspecto de la señal anterior
    // Esto permite que la señal avanzada abra en función de la señal de entrada aunque
    // las pantallas estén cerradas por no haber bloqueo
    // Si la pantalla está cerrada por otro motivo, la avanzada mostrará parada selectiva
    auto aspecto_virtual = aspecto;
    if (clase == ClaseSeñal::Virtual && bloqueo_asociado_obj != nullptr && bloqueo_asociado_obj->get_estado().estado != (dir == Lado::Impar ? EstadoBloqueo::BloqueoImpar : EstadoBloqueo::BloqueoPar))
        aspecto = Aspecto::Parada;

    // Indicar a la señal anterior el aspecto máximo que puede mostrar
    aspecto_maximo_anterior_señal = get_aspecto_anterior(aspecto_virtual);

    // Si se apaga una señal intermedia o avanzada, se cierra la señal anterior
    if ((tipo == TipoSeñal::Intermedia || tipo == TipoSeñal::Avanzada) && apagada && aspecto == Aspecto::Parada)
        aspecto_maximo_anterior_señal = Aspecto::Parada;
    
    // Restringir apertura señal anterior si los circuitos de deslizamiento no están libres
    if ((tipo == TipoSeñal::Intermedia || tipo == TipoSeñal::Avanzada) && deslizamientos.find(TipoMovimiento::Itinerario) != deslizamientos.end()) {
        auto *desliz = deslizamientos[TipoMovimiento::Itinerario];
        if (!desliz->cv_libres())
            aspecto_maximo_anterior_señal = std::min(aspecto_maximo_anterior_señal, aspecto_extendido(Aspecto::ParadaSelectivaDestellos));
    }
    
    if (frontera_salida != nullptr) {
        aspecto_maximo_anterior_señal = std::min(aspecto_maximo_anterior_señal, aspecto);
    }
    // En caso de ruta a desviada, mostrar anuncio de precaución en señal anterior
    if (agujas.velocidad < velocidad_tramo && aprec_anterior && tipo != TipoSeñal::Maniobra && tipo != TipoSeñal::Retroceso && clase != ClaseSeñal::Virtual) {
        aspecto_maximo_anterior_señal = std::min(aspecto_maximo_anterior_señal, {Aspecto::AnuncioPrecaucion, agujas});
    }

    // Las señales de retroceso, maniobra y pantallas virtuales propagan el aspecto máximo de apertura requerido por la siguiente señal siguiente
    if (tipo == TipoSeñal::Maniobra || tipo == TipoSeñal::Retroceso || clase == ClaseSeñal::Virtual) {
        if (ruta_activa != nullptr && ruta_activa->tipo == TipoMovimiento::Rebase && aspecto == Aspecto::Parada)
            aspecto_maximo_anterior_señal = Aspecto::Parada;
        aspecto_maximo_anterior_señal = std::min(aspecto_maximo_anterior_señal, aspecto_requerido_siguiente);
        desviada_propagada = agujas;
        id_señal_focos = sig_señal_focos != nullptr ? sig_señal_focos->id : id_elemento();
    }
}
void señal_fundamental_impl::determinar_focos()
{
    if (estado_foco_señal.empty()) {
        focos_mandados_mask = 0;
        aspecto_campo_reconocido = true;
        return;
    }
    fusion = false;
    std::map<FocoSeñal, EstadoFocoSeñal> *combinacion = nullptr;
    int combinacion_pantalla = 0;
    while (!combinacion) {
        auto it = combinaciones_focos.find(aspecto.aspecto);
        if (it != combinaciones_focos.end() && !it->second.empty()) {
            // Probar una combinación que no tenga focos fundidos
            for (auto &comb : it->second) {
                bool disponible = true;
                for (auto &[foco, estado] : comb) {
                    if (!estado_foco_señal.contains(foco) || estado_foco_señal[foco] == EstadoFocoSeñal::Fundido) {
                        disponible = false;
                        break;
                    }
                }
                if (disponible) {
                    combinacion = &comb;
                    break;
                }
            }
        }
        if (combinacion && aspecto.velocidad.velocidad > 0 && (aspecto != Aspecto::AnuncioPrecaucion || aspecto.velocidad.velocidad != pajarita)) {
            for (int i=0; i<aspectos_pantalla.size(); i++) {
                if (aspectos_pantalla[i] == aspecto.velocidad && estado_pantalla[i] != EstadoFocoSeñal::Fundido) {
                    combinacion_pantalla = i+1;
                    break;
                }
            }
            if (!combinacion_pantalla)
                combinacion = nullptr;
        }
        if (combinacion) break;

        auto prev_aspecto = aspecto;
        do {
            auto asp = get_aspecto_degradado(aspecto);
            // Si no hay ningún aspecto válido, mantener el aspecto fundido y apagar la señal
            if (asp == aspecto) {
                aspecto = prev_aspecto;
                break;
            }
            aspecto = asp;
        } while (!is_aspecto_disponible(aspecto));
        if (aspecto == prev_aspecto) break;

        fusion = true;
    }
    //if (fusion) aspecto_bloqueado = aspecto;
    apagada = false;
    if (!combinacion) {
        apagada = true;

        if (is_aspecto_disponible(aspecto)) {
            // Mandar la primera combinación disponible para que se encienda la señal en cuanto se reponga la lámpara
            for (auto &comb : combinaciones_focos[aspecto.aspecto]) {
                bool disponible = true;
                for (auto &[foco, estado] : comb) {
                    if (!estado_foco_señal.contains(foco)) {
                        disponible = false;
                        break;
                    }
                }
                if (disponible) {
                    combinacion = &comb;
                    break;
                }
            }
        }
    }
    dependencias[id.dependencia]->set_alarma(TipoAlarma::SE, this, apagada ? 2 : (fusion ? 1 : 0), true);
    if (bloqueo_asociado && (tipo == TipoSeñal::Intermedia || tipo == TipoSeñal::Avanzada) && fusion) {
        auto *blq = bloqueos[*bloqueo_asociado];
        if (blq->is_normalizado()) {
            blq->update();
        }
    }
    unsigned int mask = 0;
    if (combinacion != nullptr) {
        for (auto &[foco, estado] : *combinacion) {
            mask |= ((unsigned int)estado)<<(2*(int)foco);
        }
    }
    mask |= combinacion_pantalla<<(2*(int)FocoSeñal::Pantalla);
    if (mask != focos_mandados_mask) {
        aspecto_campo_reconocido = false;
        focos_mandados_mask = mask;
        ultimo_cambio_focos = get_milliseconds();
    }
    if (combinacion != nullptr) {
        if (ultimo_cambio_focos_campo > ultimo_cambio_focos) {
            bool rec = true;
            for (auto &[foco, estado] : *combinacion) {
                if (estado_foco_señal[foco] == EstadoFocoSeñal::Apagado || estado_foco_señal[foco] == EstadoFocoSeñal::Fundido) {
                    rec = false;
                    break;
                }
            }
            if (rec)
                aspecto_campo_reconocido = true;
        }
        if (get_milliseconds() - ultimo_cambio_focos > 15000 || ultimo_cambio_focos_campo - ultimo_cambio_focos > 5000) {
            for (auto &[foco, estado] : *combinacion) {
                if (estado_foco_señal[foco] == EstadoFocoSeñal::Apagado && !deteccion_fusion_fria) {
                    estado_foco_señal[foco] = EstadoFocoSeñal::Fundido;
                }
            }
            if (combinacion_pantalla > 0 && estado_pantalla[combinacion_pantalla - 1] == EstadoFocoSeñal::Apagado && !deteccion_fusion_fria) {
                estado_pantalla[combinacion_pantalla - 1] = EstadoFocoSeñal::Fundido;
            }
        }
        if (dependencias[id.dependencia]->cerrada && !deteccion_fusion_fria && get_milliseconds() - ultimo_cambio_focos > 30000) {
            if (normalizar_fusion())
                ultimo_cambio_focos = get_milliseconds();
        }
    }
}
void señal_impl::update()
{
    unsigned int prev_mask = focos_mandados_mask;
    auto prev_aspecto = aspecto;
    estado_inicio_ruta prev_estado_inicio = estado_inicio;
    señal_fundamental *anterior_sig_señal_focos = sig_señal_focos;

    proximidad_señal.update();

    determinar_aspecto();

    // Gestionar reconocimiento de anuncio de precaución
    if (aspecto <= Aspecto::Parada)
        aprec_anterior_reconocido = ReconocimientoAnuncioPrecaucion::Inactivo;
    else if (aspecto < prev_aspecto && aprec_anterior_reconocido != ReconocimientoAnuncioPrecaucion::Inactivo)
        aprec_anterior_reconocido = ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento;

    ReconocimientoAnuncioPrecaucion prev_rec = aprec_reconocido;
    if (aspecto == Aspecto::AnuncioPrecaucion) {
        if (aprec_reconocido != ReconocimientoAnuncioPrecaucion::Reconocido) {
            aprec_reconocido = ReconocimientoAnuncioPrecaucion::NoReconocido;
            if (prev_aspecto != aspecto) {
                inicio_aprec = get_milliseconds();
                if (prev_aspecto <= Aspecto::Parada) {
                    aprec_reconocido = ReconocimientoAnuncioPrecaucion::Reconocido;
                }
            }
            if (get_milliseconds() - inicio_aprec > 10000 && aspecto_campo_reconocido) {
                aprec_reconocido = ReconocimientoAnuncioPrecaucion::Reconocido;
                inicio_aprec = get_milliseconds();
            }
        }
    } else if (aprec_reconocido == ReconocimientoAnuncioPrecaucion::Reconocido) {
        if (aspecto > Aspecto::Parada || !paso_circulacion)
            aprec_reconocido = ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento;
        else
            aprec_reconocido = ReconocimientoAnuncioPrecaucion::Inactivo;
    } else if (aprec_reconocido == ReconocimientoAnuncioPrecaucion::NoReconocido) {
        aprec_reconocido = ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento;
    }
    if (anterior_sig_señal_focos != sig_señal_focos) {
        if (anterior_sig_señal_focos != nullptr) stop_managing_topic("signal/"+id_to_mqtt(anterior_sig_señal_focos->id.id)+"/rec_aprec");
        if (sig_señal_focos != nullptr) start_managing_topic("signal/"+id_to_mqtt(sig_señal_focos->id.id)+"/rec_aprec");
    }
    if (anterior_sig_señal_focos == nullptr) anterior_sig_señal_focos = sig_señal_focos;
    if (anterior_sig_señal_focos != nullptr && anterior_sig_señal_focos != sig_señal_focos) {
        if (aprec_reconocido == ReconocimientoAnuncioPrecaucion::Reconocido || aprec_reconocido == ReconocimientoAnuncioPrecaucion::NoReconocido)
            aprec_reconocido = ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento;
    }
    if (prev_rec != aprec_reconocido && anterior_sig_señal_focos != nullptr && aprec_reconocido != ReconocimientoAnuncioPrecaucion::Inactivo) {
        log(id, "anuncio de precaución " + to_string(aprec_reconocido), LOG_INFO);
        send_message("signal/"+id_to_mqtt(anterior_sig_señal_focos->id.id)+"/rec_aprec", json(aprec_reconocido).dump());
    }

    if (clear_request && ruta_necesaria && ruta_activa == nullptr) clear_request = false;
    if (aspecto < prev_aspecto && (!sucesion_automatica || !paso_circulacion)) {
        // Si la señal cierra en stick, es necesario volver a mandar la ruta para que vuelva a abrir
        if (cierre_stick && ruta_necesaria && !dependencias[id.dependencia]->cerrada && (ruta_activa == nullptr || ruta_activa->es_ruta)) aspecto_bloqueado = aspecto;
    }
    if (aspecto_bloqueado < Aspecto::ViaLibre && aspecto < aspecto_bloqueado) aspecto_bloqueado = Aspecto::ViaLibre;

    if (aspecto > Aspecto::Parada) {
        rebasada = false;
        ultimo_paso_abierta = get_milliseconds();
    }
    estado_inicio = get_estado_inicio();

    paso_circulacion = false;

    send_state(aspecto != prev_aspecto || prev_mask != focos_mandados_mask, estado_inicio != prev_estado_inicio);
}
bool señal_impl::is_aspecto_disponible(aspecto_extendido asp)
{
    if (!señal_fundamental_impl::is_aspecto_disponible(asp)) return false;
    bool bla = bloqueo_asociado_obj != nullptr && (bloqueo_asociado_obj->tipo == TipoBloqueo::BLAU || bloqueo_asociado_obj->tipo == TipoBloqueo::BLAD || bloqueo_asociado_obj->tipo == TipoBloqueo::BLAB);
    if (asp == Aspecto::AnuncioParada && bla)
        return false;
    return true;
}
bool señal_fundamental_impl::normalizar_fusion()
{
    bool normalizada = false;
    for (auto &[foco, estado] : estado_foco_señal) {
        if (estado == EstadoFocoSeñal::Fundido) {
            estado = EstadoFocoSeñal::Apagado;
            normalizada = true;
        }
    }
    return normalizada;
}
RespuestaMando señal_impl::mando(const std::string &cmd, int me)
{
    if (me_pendiente && me == 0) return RespuestaMando::MandoEspecialEnCurso;
    bool pend = me_pendiente;
    me_pendiente = false;
    if (me < 0) return pend ? RespuestaMando::Aceptado : RespuestaMando::OrdenRechazada;
    if (cmd == "CS" || cmd == "CSEÑ") {
        if (clear_request) {
            log(id, "cierre señal", LOG_DEBUG);
            clear_request = false;
            return RespuestaMando::Aceptado;
        }
    } else if (cmd == "NPS" && !ruta_necesaria) {
        if (!clear_request || aspecto_bloqueado < Aspecto::ViaLibre || normalizar_fusion()) {
            log(id, "normalizar señal", LOG_DEBUG);
            clear_request = true;
            aspecto_bloqueado = Aspecto::ViaLibre;
            return RespuestaMando::Aceptado;
        }
    } else if (cmd == "BS") {
        if (!bloqueo_señal) {
            log(id, "bloqueo señal", LOG_DEBUG);
            bloqueo_señal = true;
            return RespuestaMando::Aceptado;
        }
    } else if (cmd == "ABS" || cmd == "DS") {
        if (bloqueo_señal) {
            if (me) {
                log(id, "anular bloqueo señal", LOG_DEBUG);
                bloqueo_señal = false;
                return RespuestaMando::Aceptado;
            } else {
                me_pendiente = true;
                return RespuestaMando::MandoEspecialNecesario;
            }
        } 
    } else if (cmd == "SA") {
        if (!sucesion_automatica) {
            log(id, "sucesión automática", LOG_DEBUG);
            sucesion_automatica = true;
            return RespuestaMando::Aceptado;
        }
    } else if (cmd == "ASA") {
        if (sucesion_automatica) {
            log(id, "anular sucesión automática", LOG_DEBUG);
            sucesion_automatica = false;
            return RespuestaMando::Aceptado;
        }
    } else if (cmd == "DAI" || cmd == "DAB") {
        bool aceptado = false;
        if (ruta_fai != nullptr && ruta_fai->cancelar_fai()) aceptado = true;
        if (ruta_activa != nullptr && ruta_activa->es_ruta && ((ruta*)ruta_activa)->get_señal_inicio() == this && ((ruta*)ruta_activa)->dai(cmd == "DAB")) aceptado = true;
        return aceptado ? RespuestaMando::Aceptado : RespuestaMando::OrdenRechazada;
    } else if (cmd == "AFA") {
        if (ruta_fai != nullptr) {
            return ruta_fai->mando(ruta_fai->id_inicio, ruta_fai->id_destino, cmd);
        }
    }
    return RespuestaMando::OrdenRechazada;
}
ruta_deslizamiento *señal_impl::get_deslizamiento(movimiento *m)
{
    if (m->es_ruta && ((ruta*)m)->ertms) return nullptr;
    auto it = deslizamientos.find(m->tipo);
    if (it == deslizamientos.end()) return nullptr;
    return it->second; 
}
#define SIG_FOCO(x) estado_foco_señal.contains(x) ? (estado_foco_señal[x] == EstadoFocoSeñal::Fundido ? 3 : 1) : 0
RemotaSIG señal_fundamental_impl::get_estado_remota_sig()
{
    RemotaSIG r;
    r.SIG_DAT = 1;
    if (tipo == TipoSeñal::Maniobra || tipo == TipoSeñal::Retroceso) r.SIG_TIPO = 0;
    else r.SIG_TIPO = (tipo == TipoSeñal::Intermedia || tipo == TipoSeñal::Avanzada) && !aspectos_disponibles.contains(Aspecto::ParadaSelectiva) && !aspectos_disponibles.contains(Aspecto::ParadaSelectivaDestellos) ? 1 : 2;
    r.SIG_EAR = 0;
    switch (aspecto.aspecto) {
        default:
            r.SIG_IND = 0;
            break;
        case Aspecto::Parada:
            r.SIG_IND = 1;
            break;
        case Aspecto::RebaseAutorizado:
            r.SIG_IND = 4;
            break;
        case Aspecto::RebaseAutorizadoDestellos:
            r.SIG_IND = 5;
            break;
        case Aspecto::IndicadoraDesviada:
        case Aspecto::IndicadoraDirecta:
        case Aspecto::MovimientoAutorizado:
            r.SIG_IND = 6;
            break;
        case Aspecto::ParadaDiferida:
            r.SIG_IND = 13;
            break;
        case Aspecto::ParadaSelectiva:
            r.SIG_IND = 2;
            break;
        case Aspecto::ParadaSelectivaDestellos:
            r.SIG_IND = 3;
            break;
        case Aspecto::ViaLibreCondicional:
        case Aspecto::Precaucion:
            r.SIG_IND = 12;
            break;
        case Aspecto::PreanuncioParada:
        case Aspecto::AnuncioParada:
            r.SIG_IND = 8;
            break;
        case Aspecto::AnuncioPrecaucion:
            r.SIG_IND = 10;
            break;
        case Aspecto::ViaLibre:
            r.SIG_IND = 11;
            break;
    }
    if (apagada) r.SIG_IND = 0;
    r.SIG_FOCO_R = SIG_FOCO(FocoSeñal::R);
    r.SIG_FOCO_BL_C = SIG_FOCO(FocoSeñal::Bc);
    r.SIG_FOCO_BL_V = SIG_FOCO(FocoSeñal::Bv);
    r.SIG_FOCO_BL_H = SIG_FOCO(FocoSeñal::Bh);
    r.SIG_FOCO_AZ = SIG_FOCO(FocoSeñal::Az);
    r.SIG_FOCO_AM = SIG_FOCO(FocoSeñal::A);
    r.SIG_FOCO_V = SIG_FOCO(FocoSeñal::V);
    r.SIG_ME = 0;
    r.SIG_B = 0;
    r.SIG_UIC = 0;
    r.SIG_SA = 0;
    r.SIG_FAI = 0;
    r.SIG_GRP_ARS = 0;
    return r;
}
RemotaSIG señal_impl::get_estado_remota_sig()
{
    RemotaSIG r = señal_fundamental_impl::get_estado_remota_sig();
    r.SIG_ME = me_pendiente ? 1 : 0;
    r.SIG_B = bloqueo_señal ? 1 : 0;
    r.SIG_SA = sucesion_automatica ? 1 : 0;
    if (ruta_fai != nullptr) {
        r.SIG_FAI = ruta_fai->get_estado_fai_remota();
    }
    return r;
}
RemotaIMV señal_impl::get_estado_remota_imv()
{
    RemotaIMV i;
    if (ruta_activa != nullptr && ruta_activa->es_ruta && ((ruta*)ruta_activa)->get_señal_inicio() == this) {
        i = ((ruta*)ruta_activa)->get_estado_remota_inicio();
    } else {
        i.IMV_DAT = 1;
        i.IMV_DIF_VAL = 0;
        i.IMV_EST = rebasada ? 7 : 0;
    }
    return i;
}
RemotaPV señal_impl::get_estado_remota_pv()
{
    RemotaPV r;
    r.PV_DAT = 1;
    // NAS 831: 0 = rojo (cerrada), 1 = azul (abierta)
    r.PV_IND = aspecto == Aspecto::Parada ? 0 : 1;
    // Mando individual de cierre (CS) activo: only a signal that opens
    // without a route keeps clear_request off because of a CS.
    r.PV_CS_IND = !ruta_necesaria && !clear_request ? 1 : 0;
    return r;
}
estado_inicio_ruta señal_impl::get_estado_inicio()
{
    estado_inicio_ruta e;
    if (ruta_activa != nullptr && ruta_activa->es_ruta && ((ruta*)ruta_activa)->get_señal_inicio() == this) {
        e = ((ruta*)ruta_activa)->get_estado_inicio();
    }
    e.rebasada = rebasada;
    e.bloqueo_señal = bloqueo_señal;
    e.sucesion_automatica = sucesion_automatica;
    e.me_pendiente = me_pendiente;
    if (ruta_fai != nullptr) {
        e.fai = ruta_fai->get_estado_fai();
    }
    return e;
}
void señal_impl::message_cv(const id_elemento &id, estado_cv ev)
{
    cv *cv_inicio = get_cv_inicio();
    if (cv_inicio == nullptr || cv_inicio->id != id) return;

    // Detección de paso de tren por la señal
    paso_circulacion = false;
    if (ev.is_ocupacion(lado)) {
        // Con el paso de la circulación se cierra la señal, salvo en maniobras
        if (ruta_activa != nullptr && ruta_activa->tipo != TipoMovimiento::Maniobra && (!sucesion_automatica || ruta_activa->tipo != TipoMovimiento::Itinerario) && (aspecto > Aspecto::Parada || get_milliseconds() - ultimo_paso_abierta > 30000)) {
            for (auto &sig : ruta_activa->get_señales()) {
                if (sig == this) {
                    ruta_activa = nullptr;
                    break;
                }
                if (sig->ruta_activa == ruta_activa) break;
            }
        }
        ultimo_paso = get_milliseconds();
        if (ev.evento && (ev.evento->seccion.id == "" || (ev.evento->seccion == seccion->id && ev.evento->pin == pin))) {
            // Si la señal estaba cerrada, es un rebase de señal
            if (aspecto <= Aspecto::Parada) {
                if (ruta_necesaria && get_milliseconds() - ultimo_paso_abierta > 30000) {
                    rebasada = true;
                    log(this->id, "rebasada", LOG_WARNING);
                }
            // Si estaba abierta, es un paso normal de circulación
            } else {
                ultimo_paso_abierta = get_milliseconds();
                paso_circulacion = true;
            }
        } else if (!ev.evento && !cv_inicio->ocupacion_intempestiva) {
            paso_circulacion = true;
        }
    }
    if (cv_libre(ev.estado)) ultimo_paso = 0;
}
cv* señal_impl::get_cv_inicio()
{
    auto *sec = seccion;
    auto *prv = seccion_prev;
    Lado dir = lado;
    while (sec != nullptr) {
        if (sec->get_cv() != nullptr) return sec->get_cv();
        auto next = sec->siguiente_seccion(prv, dir, false);
        prv = sec;
        sec = next;
    }
    return nullptr;
}
nodo_proximidad::nodo_proximidad(seccion_via *seccion, seccion_via *siguiente, Lado dir, const std::set<id_elemento> &secs_inicio_proximidad, int zona) : seccion(seccion), siguiente(siguiente), dir(dir), zona(zona)
{
    if (secs_inicio_proximidad.empty()) return;
    std::vector<std::pair<seccion_via *, Lado>> prev;
    seccion->prev_secciones(siguiente, dir, prev, false);
    bool end = secs_inicio_proximidad.find(seccion->id) != secs_inicio_proximidad.end();
    for (auto &[sec, l] : prev) {
        if (end && secs_inicio_proximidad.find(sec->id) == secs_inicio_proximidad.end())
            continue;
        prev_nodos.push_back(std::make_unique<nodo_proximidad>(sec, seccion, l, secs_inicio_proximidad, seccion->get_cv() == nullptr ? zona : 2));
    }
}
void nodo_proximidad::update(bool activo)
{
    if (!this->activo && !activo) return;
    prev_activo = nullptr;
    this->activo = activo;
    if (!activo) {
        for (auto &n : prev_nodos) {
            n->update(false);
        }
        return;
    }
    bool fallback = true;
    for (auto &n : prev_nodos) {
        Lado l = dir;
        auto *sig = seccion->siguiente_seccion(n->seccion, l, true);
        if (sig != nullptr) {
            if (sig == siguiente) prev_activo = n.get();
            fallback = false;
            break;
        }
    }
    if (fallback) {
        for (auto &n : prev_nodos) {
            Lado l = dir;
            if (siguiente == seccion->siguiente_seccion(n->seccion, l)) {
                prev_activo = n.get();
                break;
            }
        }
    }
    for (auto &n : prev_nodos) {
        n->update(n.get() == prev_activo);
    }
}
proximidad::proximidad(señal_impl *señal_inicio, const std::set<id_elemento> &secs_inicio_proximidad) : 
    señal_fin(señal_inicio),
    secciones_inicio_proximidad(secs_inicio_proximidad),
    root(señal_inicio->seccion_prev != nullptr ? std::make_unique<nodo_proximidad>(señal_inicio->seccion_prev, señal_inicio->seccion, señal_inicio->lado_prev, secs_inicio_proximidad, 1) : nullptr)
{
}
void señal_avanzada_sin_parada::determinar_aspecto()
{
    seccion_via *sec_act = seccion;
    Lado dir = lado;
    int in = pin;
    sig_señal = nullptr;
    while (sig_señal_focos == nullptr && sec_act != nullptr) {
        auto &avs = sec_act->lista_señales(lado, pin, ClaseSeñal::Avanzada);
        if (sec_act == seccion) {
            for (int i=0; i<avs.size(); i++) {
                if (avs[i] == this && i+1<avs.size()) {
                    sig_señal_focos = (señal_fundamental*)avs[i+1];
                    break;
                }
            }
        } else if (!avs.empty()) {
            sig_señal_focos = (señal_fundamental*)avs[0];
        }
        if (sig_señal_focos != nullptr) break;

        Lado l = dir;
        seccion_via *next = sec_act->siguiente_seccion(in, dir);
        if (next == nullptr) break;
        in = next->get_in(sec_act, l);
        sec_act = next;
        dir = l;
        if (sec_act == seccion) break;

        señal_fundamental *sig = sec_act->señal_inicio(dir, in);
        if (sig != nullptr) {
            auto it = señales.find(sig->id_señal_focos);
            if (it != señales.end()) sig_señal_focos = it->second;
            else if (sig->id_señal_focos.id == "") sig_señal_focos = sig;
            sig_señal = sig;
            break;
        }
    }
    
    aspecto_extendido aspecto_requerido_siguiente = sig_señal_focos != nullptr ? sig_señal_focos->aspecto_maximo_anterior_señal : aspecto_minimo;
    aspecto = std::max(aspecto_requerido_siguiente, aspecto_minimo);

    if (aspecto > aspecto_bloqueado) aspecto = aspecto_bloqueado;

    while (!is_aspecto_disponible(aspecto)) {
        auto asp = get_aspecto_degradado(aspecto);
        if (asp == aspecto) {
            aspecto = aspecto_minimo;
            break;
        }
        aspecto = asp;
    }

    determinar_focos();

    // Indicar a la señal anterior el aspecto máximo que puede mostrar
    aspecto_maximo_anterior_señal = get_aspecto_anterior(aspecto);

    // Propagar aspecto restrictivo a la señal anterior que ordene parada
    if (sig_señal_focos != nullptr && sig_señal_focos->aspecto_maximo_anterior_señal < aspecto)
        aspecto_maximo_anterior_señal = std::min(aspecto_maximo_anterior_señal, sig_señal_focos->aspecto_maximo_anterior_señal);
    if (sig_señal != nullptr && sig_señal->aspecto_maximo_anterior_señal < aspecto)
        aspecto_maximo_anterior_señal = std::min(aspecto_maximo_anterior_señal, sig_señal->aspecto_maximo_anterior_señal);
}
void señal_avanzada_sin_parada::update()
{
    unsigned int prev_mask = focos_mandados_mask;
    auto prev_aspecto = aspecto;

    determinar_aspecto();

    ReconocimientoAnuncioPrecaucion prev_rec = aprec_reconocido;
    if (aspecto == Aspecto::AnuncioPrecaucion) {
        if (sig_señal_focos == nullptr) {
            aprec_reconocido = ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento;
        } else if (aspecto != prev_aspecto) {
            bool cvs_ocupados = false;
            seccion_via *sec_act = seccion;
            Lado dir = lado;
            int in = pin;
            while (sec_act != nullptr) {
                if (sec_act->get_cv() != nullptr && !cv_libre(sec_act->get_cv()->get_state())) {
                    cvs_ocupados = true;
                    break;
                }

                Lado l = dir;
                seccion_via *next = sec_act->siguiente_seccion(in, l);
                if (next == nullptr) break;
                in = next->get_in(sec_act, l);
                sec_act = next;
                dir = l;
                if (sec_act == seccion || sec_act->señal_inicio(dir, in) == sig_señal_focos) break;
            }
            if (cvs_ocupados)
                aprec_reconocido = ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento;
            else
                aprec_reconocido = ReconocimientoAnuncioPrecaucion::Reconocido;
        }
    } else if (aprec_reconocido == ReconocimientoAnuncioPrecaucion::Reconocido) {
        aprec_reconocido = ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento;
    } else if (sig_señal_focos != nullptr && sig_señal_focos->aspecto <= Aspecto::Parada) {
        aprec_reconocido = ReconocimientoAnuncioPrecaucion::Inactivo;
    }
    if (prev_rec != aprec_reconocido && sig_señal_focos != nullptr && aprec_reconocido != ReconocimientoAnuncioPrecaucion::Inactivo) {
        log(id, "anuncio de precaución " + to_string(aprec_reconocido), LOG_INFO);
        send_message("signal/"+id_to_mqtt(sig_señal_focos->id.id)+"/rec_aprec", json(aprec_reconocido).dump());
    }

    if (aspecto_bloqueado < Aspecto::ViaLibre && aspecto < aspecto_bloqueado) aspecto_bloqueado = Aspecto::ViaLibre;

    if (aspecto != prev_aspecto || prev_mask != focos_mandados_mask)
        send_state();
}
