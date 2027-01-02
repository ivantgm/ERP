#include "ClassEventoNFe.h"
#include "ClassNFe.h"
#include "ClassNotaDevolucao.h"
#include "ClassXmlNFe.h"
#include "Util.h"
#include <algorithm>

using Arquivo = ClassEmissorNFe::Arquivo;

static const char* const NAMESPACE = "http://www.portalfiscal.inf.br/nfe";
static const char* const REGISTRADOS = "(135, 136, 155)"; // o 136 e so sem a nota do lado, e o 155, fora do prazo
static const int DUPLICADO = 573;

// O schema so aceita este texto, com ou sem os acentos.
static const char* const CONDICOES = "A Carta de Correcao e disciplinada pelo paragrafo 1o-A do art. 7o do Convenio S/N, de 15 de dezembro de 1970 e "
    "pode ser utilizada para regularizacao de erro ocorrido na emissao de documento fiscal, desde que o erro nao esteja relacionado com: I - as "
    "variaveis que determinam o valor do imposto tais como: base de calculo, aliquota, diferenca de preco, quantidade, valor da operacao ou da "
    "prestacao; II - a correcao de dados cadastrais que implique mudanca do remetente ou do destinatario; III - a data de emissao ou de saida.";

static bool Um(int codigo, std::initializer_list<int> opcoes)
{
    return std::find(opcoes.begin(), opcoes.end(), codigo) != opcoes.end();
}

// tpEvento
static const char* const CARTA = "110110";
static const char* const CANCELAMENTO = "110111";
static const char* const SUBSTITUICAO = "110112"; // tambem cancela
static const char* const TODOS = "('110110', '110111', '110112')";

// A Sefaz so aceita o por substituicao na NFC-e. Na NF-e, a partir de 05/05/2027, e so com o DANFE Simplificado Tipo 2.
const char* ClassEventoNFe::Dados::Codigo(Tipo tipo) const
{
    return tipo == Tipo::Correcao ? CARTA : substituta.empty() || modelo != "65" ? CANCELAMENTO : SUBSTITUICAO;
}

static wxString Codigos(ClassEventoNFe::Tipo tipo)
{
    return tipo == ClassEventoNFe::Tipo::Cancelamento ? "('110111', '110112')" : "('110110')";
}

static long Horas(const wxString& fuso) // "-03:00"
{
    long horas = 0;
    fuso.Left(3).ToLong(&horas);
    return horas;
}

ClassEventoNFe::Dados ClassEventoNFe::Ler(const wxString& nota) const
{
    const DataSet dados = database.Execute("SELECT n.id, n.situacao, n.id_empresa, n.chave, n.protocolo, n.numero, n.modelo, s.chave FROM nota_fiscal n "
        "LEFT JOIN nota_fiscal s ON s.id = n.id_substituta AND s.situacao = 'A' WHERE n.u_delete IS NULL AND n.id = " + database.Escapar(nota));
    if (dados.linhas.empty()) {
        throw ERPException(L"A nota não foi encontrada. Ela pode ter sido excluída.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    return { linha[0], linha[1], linha[2], linha[3], linha[4], linha[5], linha[6], linha[7] };
}

// A devolucao de compra acompanha a nota, tambem se o que se descobriu foi um cancelamento de antes.
ClassEventoNFe::Resultado ClassEventoNFe::Enviar(const wxString& nota, Tipo tipo, const wxString& digitado)
{
    ClassNotaDevolucao devolucao(database);
    if (tipo == Tipo::Cancelamento) {
        devolucao.EnsaiarCancelamento(nota);
    }
    Resultado resultado = Pedir(nota, tipo, digitado);
    if (Ler(nota).situacao == "C") {
        resultado.mensagem += devolucao.NotaCancelada(nota);
    }
    return resultado;
}

ClassEventoNFe::Resultado ClassEventoNFe::Pedir(const wxString& nota, Tipo tipo, const wxString& digitado)
{
    const wxString texto = ClassXmlNFe::Limpar(digitado);
    if (texto.length() < Minimo() || texto.length() > Maximo(tipo)) {
        throw ERPException(wxString::Format(L"%s precisa ter de %zu a %zu letras, e tem %zu.", tipo == Tipo::Cancelamento ? L"O motivo" : L"A correção",
            Minimo(), Maximo(tipo), texto.length()));
    }
    const Dados dados = Ler(nota);
    if (dados.situacao != "A") {
        throw ERPException(dados.situacao == "C" ? L"Esta nota já está cancelada." : L"Só uma nota autorizada pode ser cancelada ou ter carta de correção.");
    }
    if (tipo == Tipo::Correcao && dados.modelo == "65") {
        throw ERPException(L"A NFC-e não tem carta de correção. Se for preciso, cancele em até 30 minutos e emita outra.");
    }
    const wxString codigo = dados.Codigo(tipo);
    ClassSefaz sefaz(database, dados.empresa, dados.modelo, executor);
    const wxString sem_resposta = L"Ainda não dá para saber se a Sefaz registrou o pedido. Tente de novo daqui a pouco: o ERP consulta a Sefaz antes de "
        L"enviar outra vez.\n\n";
    const wxString da_nota = " FROM nota_fiscal_evento WHERE u_delete IS NULL AND id_nota_fiscal = " + dados.id + " AND tipo IN " + TODOS;
    wxString motivo;
    if (!database.Execute("SELECT 1" + da_nota + " AND cstat IS NULL").linhas.empty()) { // um anterior ficou sem resposta
        if (!Conferir(dados, sefaz, motivo)) {
            return { false, sem_resposta + motivo };
        }
        if (Ler(nota).situacao == "C") {
            return JaCancelada(dados, tipo);
        }
    }

    long sequencia = 1;
    if (tipo == Tipo::Correcao) { // a duplicada tambem conta: a Sefaz tem uma com esta sequencia
        const DataSet ultima = database.Execute("SELECT COALESCE(MAX(sequencia), 0) + 1" + da_nota + " AND tipo = '110110' AND (cstat IN " +
            wxString(REGISTRADOS) + wxString::Format(" OR cstat = %d)", DUPLICADO));
        ultima.linhas.at(0)[0].ToLong(&sequencia);
        if (sequencia > 20) {
            throw ERPException(L"Esta nota já tem 20 cartas de correção, e a Sefaz não aceita mais.");
        }
    }
    const std::string evento = Montar(dados, sefaz, tipo, static_cast<int>(sequencia), texto);
    Transacao transacao(database);
    const wxString id = Inserir(dados, codigo, wxString::Format("%ld", sequencia), texto, evento);
    transacao.Confirmar();

    const ClassSefaz::Resposta resposta = sefaz.Evento(evento, id, dados.id);
    if (!resposta.enviou) {
        Excluir("id = " + id);
        return { false, L"O pedido não foi enviado.\n\n" + resposta.erro };
    }
    if (!resposta.erro.empty()) { // a consulta diz se ele foi registrado
        if (!Conferir(dados, sefaz, motivo)) {
            return { false, sem_resposta + motivo };
        }
        const bool registrado = !database.Execute("SELECT 1" + da_nota + " AND id = " + id).linhas.empty();
        return registrado ? Concluido(dados, tipo) : Resultado{ false, L"O pedido não chegou na Sefaz. Tente de novo.\n\n" + resposta.erro };
    }
    if (Um(resposta.cstat, { 135, 136, 155 })) {
        Transacao do_registro(database);
        Registrar(dados, id, evento, ClassSefaz::Elemento(resposta.xml, "retEvento"));
        do_registro.Confirmar();
        return Concluido(dados, tipo);
    }

    database.Execute("UPDATE nota_fiscal_evento SET cstat = " + wxString::Format("%d", resposta.cstat) + ", motivo = " +
        database.Escapar(resposta.xmotivo.Left(255)) + ", " + ClassEmissorNFe::Edicao(database) + " WHERE id = " + id);
    wxString mensagem = L"A Sefaz não aceitou o pedido:\n\n" + resposta.Texto();
    if (Um(resposta.cstat, { DUPLICADO, 218, 420, 580 }) && Conferir(dados, sefaz, motivo)) { // la tem algo que aqui nao tem
        if (Ler(nota).situacao == "C") {
            return JaCancelada(dados, tipo);
        }
        mensagem += L"\n\nO histórico da nota foi atualizado com o que a Sefaz tem. Confira antes de tentar de novo.";
    }
    return { false, mensagem };
}

// Na forma canonica, para ser assinado como esta.
std::string ClassEventoNFe::Montar(const Dados& dados, const ClassSefaz& sefaz, Tipo tipo, int sequencia, const wxString& texto) const
{
    const std::string codigo = dados.Codigo(tipo), chave = dados.chave.utf8_string(), escapado = ClassXmlNFe::Escapar(texto.utf8_string());
    wxString fuso;
    wxDateTime quando = ClassNFe::Agora(sefaz.UF(), fuso);
    // O relogio daqui pode estar atrasado, e a Sefaz recusa um evento de antes da autorizacao. Ela pode usar outro fuso.
    const wxString autorizada = ClassSefaz::Tag(ClassSefaz::Elemento(ClassEmissorNFe::LerXML(database, dados.id).xml, "infProt"), "dhRecbto");
    wxDateTime minima;
    if (minima.ParseISOCombined(autorizada.Left(19))) {
        quando = std::max(quando, minima + wxTimeSpan::Hours(Horas(fuso) - Horas(autorizada.Mid(19))));
    }
    // Quem emite esta na chave. As series de 920 a 969 sao as de quem so tem CPF.
    const std::string documento = dados.chave.Mid(6, 14).utf8_string(), serie = dados.chave.Mid(22, 3).utf8_string();
    const std::string de_quem = serie >= "920" && serie <= "969" ? "<CPF>" + documento.substr(3) + "</CPF>" : "<CNPJ>" + documento + "</CNPJ>";
    const std::string info = std::string("<infEvento xmlns=\"") + NAMESPACE + "\" Id=\"ID" + codigo + chave +
        wxString::Format("%02d", sequencia).utf8_string() + "\"><cOrgao>" + std::to_string(sefaz.CodigoUF()) + "</cOrgao><tpAmb>" +
        std::to_string(sefaz.Ambiente()) + "</tpAmb>" + de_quem + "<chNFe>" + chave + "</chNFe><dhEvento>" +
        (quando.FormatISOCombined() + fuso).utf8_string() + "</dhEvento><tpEvento>" + codigo + "</tpEvento><nSeqEvento>" +
        std::to_string(sequencia) + "</nSeqEvento><verEvento>1.00</verEvento><detEvento versao=\"1.00\">" + (codigo == CANCELAMENTO ?
            "<descEvento>Cancelamento</descEvento><nProt>" + dados.protocolo.utf8_string() + "</nProt><xJust>" + escapado + "</xJust>" :
            codigo == SUBSTITUICAO ? "<descEvento>Cancelamento por substituicao</descEvento><cOrgaoAutor>" + std::to_string(sefaz.CodigoUF()) +
            "</cOrgaoAutor><tpAutor>1</tpAutor><verAplic>MILIOGO:ERP</verAplic><nProt>" + dados.protocolo.utf8_string() + "</nProt><xJust>" + escapado +
            "</xJust><chNFeRef>" + dados.substituta.utf8_string() + "</chNFeRef>" :
            "<descEvento>Carta de Correcao</descEvento><xCorrecao>" + escapado + "</xCorrecao><xCondUso>" + CONDICOES + "</xCondUso>") +
        "</detEvento></infEvento>";
    const std::string evento = ClassEmissorNFe::Assinar("evento", " versao=\"1.00\"", info, sefaz.Certificado());
    if (dados.chave.IsNumber()) { // o schema dos eventos ainda nao aceita a chave com letras, do CNPJ alfanumerico
        ClassXmlNFe::ConferirNoEsquema(ClassSefaz::Lote(evento, "1"), codigo == CANCELAMENTO ? "envEventoCancNFe_v1.00.xsd" :
            codigo == SUBSTITUICAO ? "envEventoCancSubst_v1.00.xsd" : "envCCe_v1.00.xsd");
    }
    return evento;
}

// ---- Resposta

bool ClassEventoNFe::Conferir(const Dados& dados, ClassSefaz& sefaz, wxString& texto)
{
    const ClassSefaz::Resposta resposta = sefaz.Consultar(dados.chave, dados.id);
    texto = resposta.Texto();
    const bool cancelada = Um(resposta.cstat, { 101, 151, 155 });
    if (!cancelada && !Um(resposta.cstat, { 100, 150 })) {
        return false;
    }
    Transacao transacao(database);
    std::string resto = resposta.xml;
    for (std::string registrado; !(registrado = ClassSefaz::Elemento(resto, "procEventoNFe")).empty();) {
        resto.erase(0, resto.find(registrado) + registrado.length());
        const std::string pedido = ClassSefaz::Elemento(registrado, "evento"), retorno = ClassSefaz::Elemento(registrado, "retEvento");
        const wxString tipo = ClassSefaz::Tag(pedido, "tpEvento"), sequencia = ClassSefaz::Tag(pedido, "nSeqEvento");
        if ((tipo != CARTA && tipo != CANCELAMENTO && tipo != SUBSTITUICAO) || !sequencia.IsNumber()) {
            continue; // o destinatario e a propria Sefaz tambem registram eventos na nota
        }
        const wxString filtro = " FROM nota_fiscal_evento e JOIN nota_fiscal_xml x ON x.id_evento = e.id WHERE e.u_delete IS NULL AND e.id_nota_fiscal = " +
            dados.id + " AND e.tipo = '" + tipo + "' AND e.sequencia = " + sequencia;
        if (!database.Execute("SELECT 1" + filtro + " AND e.cstat IN " + REGISTRADOS).linhas.empty()) {
            continue;
        }
        wxString id;
        for (const std::vector<wxString>& linha : database.Execute("SELECT e.id, HEX(x.xml)" + filtro + " AND e.cstat IS NULL").linhas) {
            if (ClassSefaz::Tag(DeHexadecimal(linha[1]), "DigestValue") == ClassSefaz::Tag(pedido, "DigestValue")) {
                id = linha[0]; // e o que ficou sem resposta
            }
        }
        if (id.empty()) { // de outro programa, ou de outro computador
            const wxString do_texto = ClassSefaz::Tag(pedido, tipo == CARTA ? "xCorrecao" : "xJust");
            id = Inserir(dados, tipo, sequencia, do_texto, pedido);
        }
        Registrar(dados, id, pedido, retorno);
    }
    if (cancelada && Ler(dados.id).situacao != "C") { // a resposta pode vir sem o evento
        database.Execute("UPDATE nota_fiscal SET situacao = 'C', cstat = 101, motivo = " + database.Escapar(resposta.xmotivo.Left(255)) + ", " +
            ClassEmissorNFe::Edicao(database) + " WHERE id = " + dados.id);
    }
    Excluir("cstat IS NULL AND id_nota_fiscal = " + dados.id + " AND tipo IN " + TODOS);
    transacao.Confirmar();
    return true;
}

void ClassEventoNFe::Registrar(const Dados& dados, const wxString& evento, const std::string& pedido, const std::string& retorno)
{
    if (ClassSefaz::Tag(retorno, "chNFe") != dados.chave || ClassSefaz::Tag(retorno, "nProt").empty()) {
        throw ERPException(L"A Sefaz respondeu que o pedido foi registrado, mas o protocolo não é o dele. Tente de novo, para consultar.");
    }
    const std::string xmlns = std::string(" xmlns=\"") + NAMESPACE + "\"";
    wxString quando = ClassSefaz::Tag(retorno, "dhRegEvento").Left(19);
    quando.Replace("T", " ");
    database.Execute("UPDATE nota_fiscal_evento SET cstat = " + database.Escapar(ClassSefaz::Tag(retorno, "cStat")) + ", motivo = " +
        database.Escapar(ClassSefaz::Tag(retorno, "xMotivo").Left(255)) + ", protocolo = " + database.Escapar(ClassSefaz::Tag(retorno, "nProt")) +
        (quando.empty() ? wxString() : ", ts_evento = " + database.Escapar(quando)) + ", " + ClassEmissorNFe::Edicao(database) + " WHERE id = " + evento);
    ClassEmissorNFe::GravarXML(database, dados.id, evento, "<?xml version=\"1.0\" encoding=\"UTF-8\"?><procEventoNFe" + xmlns + " versao=\"1.00\">" + pedido +
        retorno + "</procEventoNFe>");
    if (ClassSefaz::Tag(pedido, "tpEvento") != CARTA) {
        database.Execute("UPDATE nota_fiscal SET situacao = 'C', cstat = 101, motivo = 'Cancelamento de " + wxString(dados.modelo == "65" ? "NFC-e" : "NF-e") +
            " homologado', " +
            ClassEmissorNFe::Edicao(database) + " WHERE id = " + dados.id);
    }
}

ClassEventoNFe::Resultado ClassEventoNFe::Concluido(const Dados& dados, Tipo tipo) const
{
    const DataSet ultimo = database.Execute("SELECT protocolo FROM nota_fiscal_evento WHERE u_delete IS NULL AND tipo IN " + Codigos(tipo) +
        " AND cstat IN " + REGISTRADOS + " AND id_nota_fiscal = " + dados.id + " ORDER BY sequencia DESC LIMIT 1");
    return { true, (tipo == Tipo::Cancelamento ? dados.Nome() + " cancelada na Sefaz." : L"Carta de correção da " + dados.Nome() +
        " registrada na Sefaz.") + (ultimo.linhas.empty() ? wxString() : "\n\nProtocolo " + ultimo.linhas[0][0] + ".") };
}

// Cancelada por outro programa, ou em um pedido que tinha ficado sem resposta.
ClassEventoNFe::Resultado ClassEventoNFe::JaCancelada(const Dados& dados, Tipo tipo) const
{
    if (tipo == Tipo::Cancelamento) {
        return Concluido(dados, tipo);
    }
    return { false, L"Esta nota já está cancelada na Sefaz, e não pode mais ter carta de correção." };
}

// ---- Banco

wxString ClassEventoNFe::Inserir(const Dados& dados, const wxString& tipo, const wxString& sequencia, const wxString& texto, const std::string& xml)
{
    const wxString usuario = database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
    database.Execute("INSERT INTO nota_fiscal_evento(id_nota_fiscal, ts_evento, tipo, sequencia, texto, u_insert, ts_insert) VALUES(" + dados.id + ", " +
        database.SqlAgora() + ", '" + tipo + "', " + sequencia + ", " + database.Escapar(texto) + ", " + usuario + ", " + database.SqlAgora() + ")");
    const wxString id = wxString::Format("%lld", database.UltimoId());
    ClassEmissorNFe::GravarXML(database, dados.id, id, xml);
    return id;
}

void ClassEventoNFe::Excluir(const wxString& filtro)
{
    database.Execute("UPDATE nota_fiscal_evento SET u_delete = " + wxString::Format("%lld", database.Usuario()) + ", ts_delete = " + database.SqlAgora() +
        " WHERE u_delete IS NULL AND " + filtro);
}

wxString ClassEventoNFe::UltimoTexto(ClassDatabase& database, const wxString& nota, Tipo tipo)
{ // ate o que nao chegou na Sefaz, para nao ter que digitar de novo
    const DataSet dados = database.Execute("SELECT texto FROM nota_fiscal_evento WHERE tipo IN " + Codigos(tipo) +
        " AND id_nota_fiscal = " + database.Escapar(nota) + " ORDER BY id DESC LIMIT 1");
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

Arquivo ClassEventoNFe::LerXML(ClassDatabase& database, const wxString& nota, Tipo tipo)
{
    const DataSet dados = database.Execute("SELECT HEX(x.xml), n.chave, e.sequencia FROM nota_fiscal_evento e JOIN nota_fiscal_xml x ON x.id_evento = e.id "
        "JOIN nota_fiscal n ON n.id = e.id_nota_fiscal WHERE e.u_delete IS NULL AND x.u_delete IS NULL AND e.tipo IN " + Codigos(tipo) +
        " AND e.cstat IN " + REGISTRADOS + " AND e.id_nota_fiscal = " + database.Escapar(nota) + " ORDER BY e.sequencia DESC, e.id DESC LIMIT 1");
    if (dados.linhas.empty()) {
        return Arquivo();
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    return { linha[1] + (tipo == Tipo::Cancelamento ? wxString("-cancelamento") : "-carta-de-correcao-" + linha[2]) + "-procEventoNFe.xml", DeHexadecimal(linha[0]) };
}
