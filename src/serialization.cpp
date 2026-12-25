#include <enclavamiento.h>
std::string to_string(Lado lado)
{
    switch(lado) {
        case Lado::Impar: return "Impar";
        case Lado::Par: return "Par";
    }
    return "";
}
std::string to_string(EstadoCV estado)
{
    switch(estado) {
        case EstadoCV::Libre: return "Libre";
        case EstadoCV::Prenormalizado: return "Prenormalizado";
        case EstadoCV::OcupadoImpar: return "OcupadoImpar";
        case EstadoCV::OcupadoPar: return "OcupadoPar";
        case EstadoCV::Ocupado: return "Ocupado";
    }
    return "";
}
std::string to_string(EstadoCanton estado)
{
    switch(estado) {
        case EstadoCanton::Libre: return "Libre";
        case EstadoCanton::OcupadoMismoSentido: return "OcupadoMismoSentido";
        case EstadoCanton::Ocupado: return "Ocupado";
    }
    return "";
}
std::string to_string(Aspecto aspecto)
{
    switch(aspecto) {
        case Aspecto::Parada: return "Parada";
        case Aspecto::RebaseAutorizado: return "RebaseAutorizado";
        case Aspecto::RebaseAutorizadoDestellos: return "RebaseAutorizadoDestellos";
        case Aspecto::MovimientoAutorizado: return "MovimientoAutorizado";
        case Aspecto::IndicadoraDesviada: return "IndicadoraDesviada";
        case Aspecto::IndicadoraDirecta: return "IndicadoraDirecta";
        case Aspecto::ParadaDiferida: return "ParadaDiferida";
        case Aspecto::ParadaSelectiva: return "ParadaSelectiva";
        case Aspecto::ParadaSelectivaDestellos: return "ParadaSelectivaDestellos";
        case Aspecto::Precaucion: return "Precaución";
        case Aspecto::AnuncioParada: return "AnuncioParada";
        case Aspecto::PreanuncioParada: return "PreanuncioParada";
        case Aspecto::AnuncioPrecaucion: return "AnuncioPrecaución";
        case Aspecto::ViaLibreCondicional: return "VíaLibreCondicional";
        case Aspecto::ViaLibre: return "VíaLibre";
    }
    return "";
}
std::string to_string(const aspecto_extendido &asp)
{
    std::string str = to_string(asp.aspecto);
    if (asp.velocidad.velocidad > (asp.aspecto == Aspecto::AnuncioPrecaucion ? 30 : (asp.aspecto == Aspecto::PreanuncioParada ? 60 : 0)) || asp.velocidad.posicion != LadoAguja::Recto)
        str += "+"+to_string(asp.velocidad);
    return str;
}
std::string to_string(ReconocimientoAnuncioPrecaucion rec)
{
    switch (rec) {
        case ReconocimientoAnuncioPrecaucion::Inactivo: return "Inactivo";
        case ReconocimientoAnuncioPrecaucion::NoReconocido: return "NoReconocido";
        case ReconocimientoAnuncioPrecaucion::Reconocido: return "Reconocido";
        case ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento: return "PerdidaReconocimiento";
    }
    return "";
}
std::string to_string(EstadoBloqueo estado)
{
    switch(estado) {
        case EstadoBloqueo::Desbloqueo: return "Desbloqueo";
        case EstadoBloqueo::BloqueoImpar: return "BloqueoImpar";
        case EstadoBloqueo::BloqueoPar: return "BloqueoPar";
        case EstadoBloqueo::SinDatos: return "SinDatos";
    }
    return "";
}
std::string to_string(TipoMovimiento tipo)
{
    switch(tipo) {
        case TipoMovimiento::Ninguno: return "Ninguno";
        case TipoMovimiento::Itinerario: return "Itinerario";
        case TipoMovimiento::Maniobra: return "Maniobra";
        case TipoMovimiento::Rebase: return "Rebase";
    }
    return "";
}
std::string to_string(CompatibilidadManiobra comp)
{
    switch(comp) {
        case CompatibilidadManiobra::Compatible: return "Compatible";
        case CompatibilidadManiobra::IncompatibleBloqueo: return "IncompatibleBloqueo";
        case CompatibilidadManiobra::IncompatibleMovimiento: return "IncompatibleMovimiento";
        case CompatibilidadManiobra::IncompatibleItinerario: return "IncompatibleItinerario";
        case CompatibilidadManiobra::Incompatible: return "Incompatible";
    }
    return "";
}
std::string to_string(TipoSeñal tipo)
{
    switch (tipo) {
        case TipoSeñal::Entrada:     return "Entrada";
        case TipoSeñal::Salida:      return "Salida";
        case TipoSeñal::Avanzada:    return "Avanzada";
        case TipoSeñal::Maniobra:    return "Maniobra";
        case TipoSeñal::Retroceso:   return "Retroceso";
        case TipoSeñal::Intermedia:  return "Intermedia";
        case TipoSeñal::PostePuntoProtegido: return "PostePuntoProtegido";
    }
    return "";
}
std::string to_string(TipoIndicadora tipo)
{
    switch (tipo) {
        case TipoIndicadora::Salida:     return "Salida";
        case TipoIndicadora::Direccion:  return "Dirección";
        case TipoIndicadora::Agujas:     return "Agujas";
    }
    return "";
}
std::string to_string(ClaseSeñal clase)
{
    switch (clase) {
        case ClaseSeñal::AbsolutaFocos: return "AbsolutaFocos";
        case ClaseSeñal::PermisivaFocos: return "PermisivaFocos";
        case ClaseSeñal::Avanzada: return "Avanzada";
        case ClaseSeñal::Virtual: return "Virtual";
        case ClaseSeñal::Indicadora: return "Indicadora";
    }
    return "";
}
std::string to_string(ACTC actc)
{
    switch (actc) {
        case ACTC::NoNecesaria: return "NoNecesaria";
        case ACTC::Concedida: return "Concedida";
        case ACTC::Denegada: return "NoConcedida";
    }
    return "";
}
std::string to_string(TipoBloqueo tipo)
{
    switch (tipo) {
        case TipoBloqueo::BAU: return "BAU";
        case TipoBloqueo::BAD: return "BAD";
        case TipoBloqueo::BAB: return "BAB";
        case TipoBloqueo::BLAU: return "BLAU";
        case TipoBloqueo::BLAD: return "BLAD";
        case TipoBloqueo::BLAB: return "BLAB";
    }
    return "";
}
std::string to_string(TipoPN tipo)
{
    switch (tipo) {
        case TipoPN::Automatico: return "Automático";
        case TipoPN::Afectado: return "Afectado";
        case TipoPN::Enclavado: return "Enclavado";
    }
    return "";
}
std::string to_string(TipoSoneria tipo)
{
    switch (tipo) {
        case TipoSoneria::Apagada: return "Apagada";
        case TipoSoneria::Averia: return "Averia";
        case TipoSoneria::OcupacionProximidad: return "OcupacionProximidad";
        case TipoSoneria::EstablecimientoBloqueo: return "EstablecimientoBloqueo";
    }
    return "";
}
std::string to_string(TipoSeccion tipo)
{
    switch (tipo) {
        case TipoSeccion::Lineal: return "Lineal";
        case TipoSeccion::Aguja: return "Aguja";
        case TipoSeccion::Cruzamiento: return "Cruzamiento";
    }
    return "";
}
void to_json(json &j, const Lado &lado)
{
    j = to_string(lado);
}
void from_json(const json &j, Lado &lado)
{
    if (j == "Impar") lado = Lado::Impar;
    else if (j == "Par") lado = Lado::Par;
}
void to_json(json &j, const EstadoCV &estado)
{
    j = to_string(estado);
}
void from_json(const json &j, EstadoCV &estado)
{
    if (j == "Libre") estado = EstadoCV::Libre;
    else if (j == "Prenormalizado") estado = EstadoCV::Prenormalizado;
    else if (j == "OcupadoImpar") estado = EstadoCV::OcupadoImpar;
    else if (j == "OcupadoPar") estado = EstadoCV::OcupadoPar;
    else estado = EstadoCV::Ocupado;
}
void to_json(json &j, const EstadoCanton &estado)
{
    j = to_string(estado);
}
void from_json(const json &j, EstadoCanton &estado)
{
    if (j == "Libre") estado = EstadoCanton::Libre;
    else if (j == "OcupadoMismoSentido") estado = EstadoCanton::OcupadoMismoSentido;
    else estado = EstadoCanton::Ocupado;
}
void to_json(json &j, const EstadoBloqueo &estado)
{
    j = to_string(estado);
}
void from_json(const json &j, EstadoBloqueo &estado)
{
    if (j == "Desbloqueo") estado = EstadoBloqueo::Desbloqueo;
    else if (j == "BloqueoImpar") estado = EstadoBloqueo::BloqueoImpar;
    else if (j == "BloqueoPar") estado = EstadoBloqueo::BloqueoPar;
    else estado = EstadoBloqueo::SinDatos;
}
void to_json(json &j, const Aspecto &asp)
{
    j = to_string(asp);
}
void from_json(const json &j, Aspecto &asp)
{
    if (j == "VíaLibre") asp = Aspecto::ViaLibre;
    else if (j == "VíaLibreCondicional") asp = Aspecto::ViaLibreCondicional;
    else if (j == "AnuncioPrecaución") asp = Aspecto::AnuncioPrecaucion;
    else if (j == "PreanuncioParada") asp = Aspecto::PreanuncioParada;
    else if (j == "AnuncioParada") asp = Aspecto::AnuncioParada;
    else if (j == "Precaución") asp = Aspecto::Precaucion;
    else if (j == "ParadaSelectivaDestellos") asp = Aspecto::ParadaSelectivaDestellos;
    else if (j == "ParadaSelectiva") asp = Aspecto::ParadaSelectiva;
    else if (j == "ParadaDiferida") asp = Aspecto::ParadaDiferida;
    else if (j == "RebaseAutorizadoDestellos") asp = Aspecto::RebaseAutorizadoDestellos;
    else if (j == "RebaseAutorizado") asp = Aspecto::RebaseAutorizado;
    else if (j == "MovimientoAutorizado") asp = Aspecto::MovimientoAutorizado;
    else if (j == "IndicadoraDesviada") asp = Aspecto::IndicadoraDesviada;
    else if (j == "IndicadoraDirecta") asp = Aspecto::IndicadoraDirecta;
    else asp = Aspecto::Parada;
}
void to_json(json &j, const ReconocimientoAnuncioPrecaucion &rec)
{
    j = to_string(rec);
}
void from_json(const json &j, ReconocimientoAnuncioPrecaucion &rec)
{
    if (j == "Inactivo") rec = ReconocimientoAnuncioPrecaucion::Inactivo;
    else if (j == "NoReconocido") rec = ReconocimientoAnuncioPrecaucion::NoReconocido;
    else if (j == "Reconocido") rec = ReconocimientoAnuncioPrecaucion::Reconocido;
    else rec = ReconocimientoAnuncioPrecaucion::PerdidaReconocimiento;
}
void to_json(json &j, const TipoMovimiento &tipo)
{
    j = to_string(tipo);
}
void from_json(const json &j, TipoMovimiento &tipo)
{
    if (j == "Ninguno") tipo = TipoMovimiento::Ninguno;
    else if (j == "Itinerario") tipo = TipoMovimiento::Itinerario;
    else if (j == "Maniobra") tipo = TipoMovimiento::Maniobra;
    else if (j == "Rebase") tipo = TipoMovimiento::Rebase;
}
void from_json(const json &j, TipoFAI &tipo)
{
    if (j == "Proximidad") tipo = TipoFAI::Proximidad;
    else if (j == "ProximidadDireccional") tipo = TipoFAI::ProximidadDireccional;
    else if (j == "Reserva") tipo = TipoFAI::Reserva;
}
void to_json(json &j, const CompatibilidadManiobra &comp)
{
    j = to_string(comp);
}
void from_json(const json &j, CompatibilidadManiobra &comp)
{
    if (j == "Incompatible") comp = CompatibilidadManiobra::Incompatible;
    else if (j == "IncompatibleBloqueo") comp = CompatibilidadManiobra::IncompatibleBloqueo;
    else if (j == "IncompatibleMovimiento") comp = CompatibilidadManiobra::IncompatibleMovimiento;
    else if (j == "IncompatibleItinerario") comp = CompatibilidadManiobra::IncompatibleItinerario;
    else if (j == "Compatible") comp = CompatibilidadManiobra::Compatible;
}
void to_json(json &j, const TipoSeñal &tipo)
{
    j = to_string(tipo);
}
void from_json(const json &j, TipoSeñal &tipo)
{
    if (j == "Entrada") tipo = TipoSeñal::Entrada;
    else if (j == "Salida") tipo = TipoSeñal::Salida;
    else if (j == "Avanzada") tipo = TipoSeñal::Avanzada;
    else if (j == "Maniobra") tipo = TipoSeñal::Maniobra;
    else if (j == "Retroceso") tipo = TipoSeñal::Retroceso;
    else if (j == "Intermedia") tipo = TipoSeñal::Intermedia;
    else if (j == "PostePuntoProtegido") tipo = TipoSeñal::PostePuntoProtegido;
}
void to_json(json &j, const TipoIndicadora &tipo)
{
    j = to_string(tipo);
}
void from_json(const json &j, TipoIndicadora &tipo)
{
    if (j == "Salida") tipo = TipoIndicadora::Salida;
    else if (j == "Dirección") tipo = TipoIndicadora::Direccion;
    else if (j == "Agujas") tipo = TipoIndicadora::Agujas;
}
void to_json(json &j, const ClaseSeñal &clase)
{
    j = to_string(clase);
}
void from_json(const json &j, ClaseSeñal &clase)
{
    if (j == "AbsolutaFocos") clase = ClaseSeñal::AbsolutaFocos;
    else if (j == "PermisivaFocos") clase = ClaseSeñal::PermisivaFocos;
    else if (j == "Avanzada") clase = ClaseSeñal::Avanzada;
    else if (j == "Virtual") clase = ClaseSeñal::Virtual;
    else if (j == "Indicadora") clase = ClaseSeñal::Indicadora;
}
void to_json(json &j, const ACTC &actc)
{
    j = to_string(actc);
}
void from_json(const json &j, ACTC &actc)
{
    if (j == "NoNecesaria") actc = ACTC::NoNecesaria;
    else if (j == "Concedida") actc = ACTC::Concedida;
    else if (j == "NoConcedida") actc = ACTC::Denegada;
}
void from_json(const json &j, TipoDestino &tipo)
{
    if (j == "FinalVía") tipo = TipoDestino::FinalVia;
    else if (j == "Colateral") tipo = TipoDestino::Colateral;
    else if (j == "Señal") tipo = TipoDestino::Señal;
}

void to_json(json &j, const estado_cv &estado)
{
    j["Estado"] = estado.estado;
    j["EstadoPrevio"] = estado.estado_previo;
    j["Avería"] = estado.averia;
    j["PérdidaSecuencia"] = estado.perdida_secuencia;
    j["BTV"] = estado.btv;
    if (estado.evento) {
        j["Evento"] = *estado.evento;
    }
}
void from_json(const json &j, estado_cv &estado)
{
    if (j == "desconexion") {
        estado.estado = estado.estado_previo = EstadoCV::Ocupado;
        estado.sin_datos = true;
        estado.averia = true;
        return;
    }
    estado.estado = j["Estado"];
    if (j.contains("EstadoPrevio")) estado.estado_previo = j["EstadoPrevio"];
    estado.averia = j.value("Avería", false);
    if (j.contains("PérdidaSecuencia")) estado.perdida_secuencia = j["PérdidaSecuencia"];
    if (j.contains("BTV")) estado.btv = j["BTV"];
    if (j.contains("Evento")) {
        estado.evento = j["Evento"];
    }
}
void from_json(const json &j, evento_cv &ev)
{
    ev.lado = j["Lado"];
    ev.ocupacion = j["Ocupación"];
    if (j.contains("Sección")) {
        ev.seccion = id_elemento(j["Sección"]);
        ev.pin = j.value("Pin", 0);
    }
}
void to_json(json &j, const evento_cv &ev)
{
    j["Lado"] = ev.lado;
    j["Ocupación"] = ev.ocupacion;
    if (ev.seccion.id != "") {
        j["Sección"] = ev.seccion.id;
        j["Pin"] = ev.pin;
    }
}

void to_json(json &j, const estado_bloqueo &estado)
{
    j["Estado"] = estado.estado;
    j["Ocupado"] = estado.ocupado;
    j["Prohibido"] = estado.prohibido;
    j["Ruta"] = estado.ruta;
    j["Prioridad"] = estado.prioridad_itinerario;
    j["Escape"] = estado.escape;
    j["CierreSeñales"] = estado.cierre_señales;
    j["A/CTC"] = estado.actc;
    j["Normalizado"] = estado.normalizado;
    j["CantonesEntrada"] = estado.estado_cantones_inicio;
    j["ManiobraCompatible"] = estado.maniobra_compatible;
    j["MandoEstación"] = estado.mando_estacion;
    j["EstaciónCerrada"] = estado.estacion_cerrada;
    j["CerrarSalida"] = estado.cerrar_salida;
}
void from_json(const json &j, estado_bloqueo &estado)
{
    if (j == "desconexion") {
        estado.estado = EstadoBloqueo::SinDatos;
        return;
    }
    estado.estado = j["Estado"];
    estado.ocupado = j["Ocupado"];
    estado.prohibido = j["Prohibido"];
    estado.ruta = j["Ruta"];
    estado.prioridad_itinerario = j.value("Prioridad", lados<int>({0,0}));
    estado.escape = j["Escape"];
    estado.cierre_señales = j["CierreSeñales"];
    estado.actc = j["A/CTC"];
    estado.normalizado = j["Normalizado"];
    estado.estado_cantones_inicio = j["CantonesEntrada"];
    estado.maniobra_compatible = j["ManiobraCompatible"];
    estado.mando_estacion = j["MandoEstación"];
    estado.estacion_cerrada = j["EstaciónCerrada"];
    estado.cerrar_salida = j["CerrarSalida"];
}
void to_json(json &j, const estado_bloqueo_lado &estado)
{
    j["Estado"] = estado.estado;
    j["EstadoObjetivo"] = estado.estado_objetivo;
    j["EstadoCVs"] = estado.estado_cvs;
    j["Normalizado"] = estado.normalizado;
    j["Prohibido"] = estado.prohibido;
    j["Ruta"] = estado.ruta;
    j["Prioridad"] = estado.prioridad_itinerario;
    j["Escape"] = estado.escape;
    j["CierreSeñales"] = estado.cierre_señales;
    j["A/CTC"] = estado.actc;
    j["ManiobraCompatible"] = estado.maniobra_compatible;
    j["MandoEstación"] = estado.mando_estacion;
    j["NormalizarEscape"] = estado.normalizar_escape;
    j["NormalizarBloqueo"] = estado.normalizar_bloqueo;
    j["BloqueoSiguiente"] = estado.bloqueo_siguiente;
    j["Cerrada"] = estado.cerrada;
    j["CerrarSalida"] = estado.cerrar_salida;
}
void from_json(const json &j, estado_bloqueo_lado &estado)
{
    if (j == "desconexion") {
        estado.estado = estado.estado_objetivo = EstadoBloqueo::SinDatos;
        return;
    }
    estado.estado = j["Estado"];
    estado.estado_objetivo = j["EstadoObjetivo"];
    estado.estado_cvs = j["EstadoCVs"];
    estado.normalizado = j["Normalizado"];
    estado.prohibido = j["Prohibido"];
    estado.ruta = j["Ruta"];
    estado.prioridad_itinerario = j.value("Prioridad", 0);
    estado.escape = j["Escape"];
    estado.cierre_señales = j["CierreSeñales"];
    estado.actc = j["A/CTC"];
    estado.maniobra_compatible = j["ManiobraCompatible"];
    estado.mando_estacion = j["MandoEstación"];
    estado.normalizar_escape = j.value("NormalizarEscape", false);
    estado.normalizar_bloqueo = j.value("NormalizarBloqueo", false);
    estado.bloqueo_siguiente = j["BloqueoSiguiente"];
    estado.cerrada = j["Cerrada"];
    estado.cerrar_salida = j.value("CerrarSalida", false);
}
void to_json(json &j, const estado_mando &estado)
{
    j["Central"] = estado.central;
    j["Puesto"] = estado.puesto;
    if (estado.cedido) j["Cedido"] = *estado.cedido;
    j["Emergencia"] = estado.emergencia;
}
void from_json(const json &j, estado_mando &estado)
{
    if (j == "desconexion") return;
    estado.central = j["Central"];
    estado.puesto = j["Puesto"];
    if (j.contains("Cedido")) estado.cedido = j["Cedido"];
    estado.emergencia = j.value("Emergencia", false);
}
void to_json(json &j, const estado_dependencia &estado)
{
    j["Mando"] = estado.mando;
    j["Cerrada"] = estado.cerrada;
}
void from_json(const json &j, estado_dependencia &estado)
{
    if (j == "desconexion") return;
    estado.mando = j["Mando"];
    estado.cerrada = j.value("Cerrada", false);
}
void to_json(json &j, const estado_señal &estado)
{
    j["Aspecto"] = estado.aspecto;
    j["AspectoAnterior"] = estado.aspecto_maximo_anterior_señal;
    if (estado.desviada_propagada.velocidad < 200) j["Desviada"] = estado.desviada_propagada;
    if (estado.id_señal_focos.id != "") j["SeñalFocos"] = estado.id_señal_focos.id;
    if (estado.focos_mandados_mask > 0) j["Focos"] = estado.focos_mandados_mask;
    j["AspectoCampoReconocido"] = estado.aspecto_campo_reconocido;
}
void from_json(const json &j, estado_señal &estado)
{
    if (j == "desconexion") {
        estado.sin_datos = true;
        estado.aspecto = Aspecto::Parada;
        estado.aspecto_maximo_anterior_señal = Aspecto::Parada;
        return;
    }
    estado.aspecto = (aspecto_extendido)j["Aspecto"];
    estado.aspecto_maximo_anterior_señal = (aspecto_extendido)j["AspectoAnterior"];
    estado.aspecto_campo_reconocido = j.value("AspectoCampoReconocido", false);
    estado.desviada_propagada = j.value("Desviada", velocidad_agujas::max());
    estado.focos_mandados_mask = j.value("Focos", 0u);
    if (j.contains("SeñalFocos")) estado.id_señal_focos = id_elemento(j["SeñalFocos"]);
}
void to_json(json &j, const estado_inicio_ruta &estado)
{
    j["Tipo"] = estado.tipo;
    j["Rebasada"] = estado.rebasada;
    j["OcupadaDiferimetro"] = estado.ocupada_diferimetro;
    j["Formada"] = estado.formada;
    if (estado.fai) j["FAI"] = *estado.fai;
    j["SucesionAutomatica"] = estado.sucesion_automatica;
    j["BloqueoSenal"] = estado.bloqueo_señal;
    j["ME"] = estado.me_pendiente;
    if (estado.fin_diferimetro) j["FinDiferimetro"] = *estado.fin_diferimetro;
}
void from_json(const json &j, estado_inicio_ruta &estado)
{
    if (j == "desconexion") return;
    estado.tipo = j.value("Tipo", TipoMovimiento::Ninguno);
    estado.rebasada = j.value("Rebasada", false);
    estado.ocupada_diferimetro = j.value("OcupadaDiferimetro", false);
    estado.formada = j.value("Formada", false);
    if (j.contains("FAI")) estado.fai = j["FAI"];
    estado.sucesion_automatica = j.value("SucesionAutomatica", false);
    estado.bloqueo_señal = j.value("BloqueoSenal", false);
    estado.me_pendiente = j.value("ME", false);
    if (j.contains("FinDiferimetro")) estado.fin_diferimetro = j["FinDiferimetro"];
}
void to_json(json &j, const estado_fin_ruta &estado)
{
    j["Tipo"] = estado.tipo;
    j["Supervisada"] = estado.supervisada;
    j["Deslizamiento"] = estado.deslizamiento;
    j["BloqueoDestino"] = estado.bloqueo_destino;
    j["ME"] = estado.me_pendiente;
    if (estado.fin_diferimetro) j["FinDiferimetro"] = *estado.fin_diferimetro;
    if (estado.señal_inicio.id != "") j["SeñalInicio"] = estado.señal_inicio.id;
    if (estado.alternativo) j["Alternativo"] = *estado.alternativo;
}
void from_json(const json &j, estado_fin_ruta &estado)
{
    if (j == "desconexion") return;
    estado.tipo = j.value("Tipo", TipoMovimiento::Ninguno);
    estado.supervisada = j.value("Supervisada", false);
    estado.bloqueo_destino = j.value("BloqueoDestino", false);
    estado.me_pendiente = j.value("ME", false);
    estado.deslizamiento = j.value("Deslizamiento", false);
    if (j.contains("FinDiferimetro"))estado.fin_diferimetro = j["FinDiferimetro"];
    estado.señal_inicio = id_elemento(j.value("SeñalInicio", ""));
    estado.alternativo = j.contains("Alternativo") ? std::optional<int>(j["Alternativo"].get<int>()) : std::nullopt;
}
void to_json(json &j, const estado_reserva_seccion &reserva)
{
    j["Tipo"] = reserva.tipo;
    if (reserva.destino.id != "") j["Destino"] = reserva.destino.id;
    if (reserva.alternativo) j["Alternativo"] = *reserva.alternativo;
    if (reserva.lado) j["Lado"] = *reserva.lado;
    j["Outs"] = reserva.outs;
}
void from_json(const json &j, estado_reserva_seccion &reserva)
{
    reserva.tipo = j.value("Tipo", TipoMovimiento::Ninguno);
    reserva.destino = id_elemento(j.value("Destino", ""));
    reserva.alternativo = j.contains("Alternativo") ? std::optional<int>(j["Alternativo"].get<int>()) : std::nullopt;
    reserva.lado = j.contains("Lado") ? std::optional<Lado>(j["Lado"].get<Lado>()) : std::nullopt;
    reserva.outs = j.value("Outs", lados<int>({-1, -1}));
}
void to_json(json &j, const estado_seccion &estado)
{
    j["EstadoCV"] = estado.estado_cv;
    j["OcupaciónIntempestiva"] = estado.ocupacion_intempestiva;
    if (estado.reserva) j["Reserva"] = *estado.reserva;
    j["BV"] = estado.bv;
    j["ME"] = estado.me_pendiente;
}
void from_json(const json &j, estado_seccion &estado)
{
    if (j == "desconexion") {
        estado = estado_seccion();
        estado.estado_cv = EstadoCV::Ocupado;
        estado.sin_datos = true;
        return;
    }
    estado.sin_datos = false;
    estado.estado_cv = j.value("EstadoCV", EstadoCV::Ocupado);
    estado.ocupacion_intempestiva = j.value("OcupaciónIntempestiva", false);
    estado.reserva = j.contains("Reserva") ? std::optional<estado_reserva_seccion>(j["Reserva"].get<estado_reserva_seccion>()) : std::nullopt;
    estado.bv = j.value("BV", false);
    estado.me_pendiente = j.value("ME", false);
}
void from_json(const json &j, parametros_predeterminados &params)
{
    params.diferimetro_dai0 = j.value("DiferímetroDAI0", 20) * 1000;
    params.diferimetro_dai1 = j.value("DiferímetroDAI1", 30) * 1000;
    params.diferimetro_dai2 = j.value("DiferímetroDAI2", 2*60+30) * 1000;
    params.diferimetro_dei = j.value("DiferímetroDEI", 3*60) * 1000;
    params.diferimetro_prenormalizacion_cv = j.value("PrenormalizaciónCV", 180) * 1000;
    params.diferimetro_prenormalizacion_cv_tren = j.value("PrenormalizaciónCVTren", 20) * 1000;
    params.tiempo_espera_fai = j.value("EspaciadoFAI", 20) * 1000;
    params.fraccion_ejes_prenormalizacion = j.value("FracciónEjesPrenormalización", 0.5);
    params.prenormalizacion_libre = j.value("PrenormalizaciónLibre", true);
    params.deslizamiento_bloqueo = j.value("DeslizamientoBloqueo", false);
    params.aspecto_desviada = j.value("AspectoDesviada", Aspecto::AnuncioParada);
    params.aprec_anterior = j.value("AnuncioPrecaución", true);

    params.combinaciones_focos[Aspecto::ViaLibre].push_back({{FocoSeñal::V, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::ViaLibreCondicional].push_back({{FocoSeñal::V, EstadoFocoSeñal::Intermitente}});
    params.combinaciones_focos[Aspecto::AnuncioPrecaucion].push_back({{FocoSeñal::V, EstadoFocoSeñal::Encendido}, {FocoSeñal::A, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::Precaucion].push_back({{FocoSeñal::V, EstadoFocoSeñal::Intermitente}});
    params.combinaciones_focos[Aspecto::AnuncioParada].push_back({{FocoSeñal::A, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::PreanuncioParada].push_back({{FocoSeñal::A, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::ParadaDiferida].push_back({{FocoSeñal::A, EstadoFocoSeñal::Encendido}, {FocoSeñal::R, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::ParadaSelectivaDestellos].push_back({{FocoSeñal::Az, EstadoFocoSeñal::Intermitente}, {FocoSeñal::R, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::ParadaSelectiva].push_back({{FocoSeñal::Az, EstadoFocoSeñal::Encendido}, {FocoSeñal::R, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::MovimientoAutorizado].push_back({{FocoSeñal::Bh, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::IndicadoraDesviada].push_back({{FocoSeñal::Bh, EstadoFocoSeñal::Encendido}, {FocoSeñal::Bc, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::IndicadoraDirecta].push_back({{FocoSeñal::Bv, EstadoFocoSeñal::Encendido}, {FocoSeñal::Bc, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::RebaseAutorizado].push_back({{FocoSeñal::R, EstadoFocoSeñal::Encendido}, {FocoSeñal::Bh, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::RebaseAutorizado].push_back({{FocoSeñal::R, EstadoFocoSeñal::Encendido}, {FocoSeñal::Bv, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::RebaseAutorizado].push_back({{FocoSeñal::R, EstadoFocoSeñal::Encendido}, {FocoSeñal::Bc, EstadoFocoSeñal::Encendido}});
    params.combinaciones_focos[Aspecto::RebaseAutorizado].push_back({{FocoSeñal::R, EstadoFocoSeñal::Intermitente}});
    params.combinaciones_focos[Aspecto::RebaseAutorizadoDestellos].push_back({{FocoSeñal::R, EstadoFocoSeñal::Encendido}, {FocoSeñal::Bh, EstadoFocoSeñal::Intermitente}});
    params.combinaciones_focos[Aspecto::RebaseAutorizadoDestellos].push_back({{FocoSeñal::R, EstadoFocoSeñal::Intermitente}});
    params.combinaciones_focos[Aspecto::Parada].push_back({{FocoSeñal::R, EstadoFocoSeñal::Encendido}});
}
void to_json(json &j, const TipoBloqueo &tipo)
{
    j = to_string(tipo);
}
void from_json(const json &j, TipoBloqueo &tipo)
{
    if (j == "BAU") tipo = TipoBloqueo::BAU;
    else if (j == "BAD") tipo = TipoBloqueo::BAD;
    else if (j == "BAB") tipo = TipoBloqueo::BAB;
    else if (j == "BLAU") tipo = TipoBloqueo::BLAU;
    else if (j == "BLAD") tipo = TipoBloqueo::BLAD;
    else if (j == "BLAB") tipo = TipoBloqueo::BLAB;
}
void to_json(json &j, const TipoPN &tipo)
{
    j = to_string(tipo);
}
void from_json(const json &j, TipoPN &tipo)
{
    if (j == "Automático") tipo = TipoPN::Automatico;
    else if (j == "Afectado") tipo = TipoPN::Afectado;
    else if (j == "Enclavado") tipo = TipoPN::Enclavado;
}
void to_json(json &j, const TipoSoneria &tipo)
{
    j = to_string(tipo);
}
void from_json(const json &j, TipoSoneria &tipo)
{
    if (j == "Apagada") tipo = TipoSoneria::Apagada;
    else if (j == "Averia") tipo = TipoSoneria::Averia;
    else if (j == "EstablecimientoBloqueo") tipo = TipoSoneria::EstablecimientoBloqueo;
    else if (j == "OcupacionProximidad") tipo = TipoSoneria::OcupacionProximidad;
}
void to_json(json &j, const TipoSeccion &tipo)
{
    j = to_string(tipo);
}
void from_json(const json &j, TipoSeccion &tipo)
{
    if (j == "Lineal") tipo = TipoSeccion::Lineal;
    else if (j == "Cruzamiento") tipo = TipoSeccion::Cruzamiento;
    else if (j == "Aguja") tipo = TipoSeccion::Aguja;
}
std::string to_string(const velocidad_agujas &vel)
{
    if (vel.posicion == LadoAguja::Recto) {
        if (vel.velocidad == 0) return "";
        else if (vel.velocidad >= 200) return "R";
        else return std::to_string(vel.velocidad);
    }
    return (vel.posicion == LadoAguja::Derecha ? "D" : "I")+std::to_string(vel.velocidad);
}
void to_json(json &j, const velocidad_agujas &vel)
{
    j = to_string(vel);
}
void from_json(const json &j, velocidad_agujas &vel)
{
    if (j == "" || j == "desconexion") {
        vel = velocidad_agujas();
        return;
    } else if (j == "R") {
        vel = velocidad_agujas::max();
        return;
    }
    std::string str = j;
    char c = str[0];
    if (c == 'D') vel = {std::stoi(str.substr(1)), LadoAguja::Derecha};
    else if (c == 'I') vel = {std::stoi(str.substr(1)), LadoAguja::Izquierda};
    else if (c == 'R') vel = {std::stoi(str.substr(1)), LadoAguja::Recto};
    else vel = {std::stoi(str), LadoAguja::Recto};
}
void to_json(json &j, const aspecto_extendido &estado)
{
    j = to_string(estado);
}
void from_json(const json &j, aspecto_extendido &estado)
{
    std::string str = j;
    auto pos = str.find('+');
    if (pos == std::string::npos) {
        estado = aspecto_extendido((Aspecto)j);
    } else {
        estado = {json(str.substr(0, pos)), json(str.substr(pos+1))};
    }
}
