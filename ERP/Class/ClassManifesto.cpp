#include "ClassManifesto.h"
#include "ClassNFe.h"
#include "ClassXmlNFe.h"
#include "LeitorNFe.h"
#include "Util.h"
#include "Vigencia.h"
#include <wx/base64.h>
#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/zstream.h>
#include <algorithm>

static const char* const NAMESPACE = "http://www.portalfiscal.inf.br/nfe";
static const char* const REGISTRADOS = "(135, 136, 155, 573)"; // o 573 e a duplicidade: ja estava la
static const int DUPLICADO = 573;
static const int BLOQUEADO = 656; // consumo indevido
static const int NSU_MAIOR = 589; // o pedido passa do ultimo que ela tem
static const int POR_HORA = 20;   // downloads pela chave
static const int DIAS_PARA_MANIFESTAR = 90; // desde a autorizacao, conforme a NT 2020.001
static const size_t MAXIMO_DOCUMENTO = 50 * 1024 * 1024;

static bool Um(int codigo, std::initializer_list<int> opcoes)
{
    return std::find(opcoes.begin(), opcoes.end(), codigo) != opcoes.end();
}

static bool EhManifestacao(const wxString& tipo)
{
    return tipo == ClassManifesto::CONFIRMACAO || tipo == ClassManifesto::CIENCIA || tipo == ClassManifesto::DESCONHECIMENTO ||
        tipo == ClassManifesto::NAO_REALIZADA;
}

static const char* const CANCELAMENTOS = "('110111', '110112')";
static bool EhCancelamento(const wxString& tipo)
{
    return tipo == "110111" || tipo == "110112";
}

static wxString Plural(int quantos, const wxString& um, const wxString& varios)
{
    return wxString::Format("%d ", quantos) + (quantos == 1 ? um : varios);
}

// "2026-12-30T10:20:30-03:00" como vai para o banco, na hora do documento. Vazio se nao for uma data.
static wxString DataHora(const wxString& iso)
{
    wxDateTime quando;
    return quando.ParseISOCombined(iso.Left(19)) ? quando.FormatISOCombined(' ') : wxString();
}

static wxString Hora(const wxString& data_hora) // so a hora, se for de hoje
{
    wxDateTime quando;
    if (!quando.ParseISOCombined(data_hora.Left(19), ' ')) {
        return data_hora;
    }
    return quando.Format(quando.IsSameDate(wxDateTime::Now()) ? wxString("%H:%M") : wxString("%d/%m/%Y %H:%M"));
}

wxString ClassManifesto::Nome(const wxString& tipo)
{
    return tipo == CONFIRMACAO ? L"Confirmação da operação" : tipo == CIENCIA ? L"Ciência da operação" : tipo == DESCONHECIMENTO ?
        L"Desconhecimento da operação" : L"Operação não realizada";
}

// ---- Banco

std::vector<ClassManifesto::Empresa> ClassManifesto::Empresas(ClassDatabase& database)
{
    std::vector<Empresa> empresas;
    for (const std::vector<wxString>& linha : database.Execute("SELECT e.id_pessoa, p.nome FROM empresa e JOIN pessoa p ON p.id = e.id_pessoa "
        "WHERE e.u_delete IS NULL ORDER BY p.nome, e.id_pessoa").linhas) {
        empresas.push_back({ linha[0], linha[1] });
    }
    return empresas;
}

wxDateTime ClassManifesto::Agora(void) const
{
    wxDateTime agora;
    const DataSet dados = database.Execute("SELECT " + database.SqlAgora());
    if (dados.linhas.empty() || !agora.ParseISOCombined(dados.linhas[0][0].Left(19), ' ')) {
        throw ERPException(L"O banco de dados não informou a data e a hora.");
    }
    return agora;
}

wxString ClassManifesto::Usuario(void) const
{
    return database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

static wxString OuNulo(const ClassDatabase& database, const wxString& texto)
{
    return texto.empty() ? wxString("NULL") : database.Escapar(texto);
}

static wxString Blob(const std::string& conteudo)
{
    return "X'" + ParaHexadecimal(conteudo) + "'";
}

wxString ClassManifesto::Conexao::Filtro(void) const
{
    return " u_delete IS NULL AND id_empresa = " + empresa + wxString::Format(" AND ambiente = %d", sefaz.Ambiente());
}

ClassManifesto::Conexao ClassManifesto::Conectar(const wxString& empresa) const
{
    const DataSet dados = database.Execute("SELECT id, cpf_cnpj FROM pessoa WHERE id = " + database.Escapar(empresa));
    if (dados.linhas.empty()) {
        throw ERPException(L"A empresa não foi encontrada.");
    }
    if (dados.linhas[0][1].empty()) {
        throw ERPException(L"A empresa está sem o CNPJ, que diz à Sefaz quais notas são dela. Preencha no cadastro da empresa.");
    }
    return { ClassSefaz(database, empresa, ClassSefaz::NACIONAL, executor), dados.linhas[0][0], dados.linhas[0][1].Upper() };
}

ClassManifesto::Conexao& ClassManifesto::Conectar(const wxString& empresa, std::map<wxString, Conexao>& abertas) const
{
    const auto aberta = abertas.find(empresa);
    return aberta != abertas.end() ? aberta->second : abertas.emplace(empresa, Conectar(empresa)).first->second;
}

ClassManifesto::Nota ClassManifesto::Ler(const wxString& id) const
{
    const DataSet dados = database.Execute("SELECT id, id_empresa, chave, papel, situacao, manifestacao, numero, tem_xml FROM manifesto "
        "WHERE u_delete IS NULL AND id = " + database.Escapar(id));
    if (dados.linhas.empty()) {
        throw ERPException(L"A nota não foi encontrada no manifesto. Ela pode ter sido excluída.");
    }
    const std::vector<wxString>& l = dados.linhas[0];
    return { l[0], l[1], l[2], l[3], l[4], l[5], l[6], l[7] == "1" };
}

ClassEmissorNFe::Arquivo ClassManifesto::LerXML(ClassDatabase& database, const wxString& nota)
{
    const DataSet dados = database.Execute("SELECT chave, HEX(xml) FROM manifesto WHERE u_delete IS NULL AND id = " + database.Escapar(nota));
    if (dados.linhas.empty() || dados.linhas[0][1].empty()) {
        throw ERPException(L"O XML desta nota ainda não foi baixado. A Sefaz só libera depois que você se manifesta: a ciência da operação já basta.");
    }
    return { dados.linhas[0][0] + "-procNFe.xml", DeHexadecimal(dados.linhas[0][1]) };
}

ClassManifesto::DaCompra ClassManifesto::LerDaCompra(ClassDatabase& database, const wxString& compra)
{
    DaCompra nota;
    const wxString da_compra = " ON m.chave = c.chave AND m.id_empresa = c.id_empresa AND m.u_delete IS NULL WHERE c.id = " + database.Escapar(compra);
    const DataSet dados = database.Execute("SELECT m.id, m.numero, m.nome, m.papel, m.situacao, m.manifestacao, m.ts_autorizacao FROM compra c JOIN manifesto m" +
        da_compra + " ORDER BY m.id LIMIT 1");
    if (!dados.linhas.empty()) {
        const std::vector<wxString>& l = dados.linhas[0];
        nota.id = l[0];
        nota.nome = "NF-e " + l[1] + " de " + l[2];
        nota.manifestacao = l[5];
        nota.confirmavel = l[3] == "D" && l[4] == "A" && l[5] != CONFIRMACAO;
        nota.cancelada = l[4] == "C";
        wxDateTime autorizada;
        if (autorizada.ParseISODate(l[6].Left(10))) {
            nota.prazo = (autorizada + wxDateSpan::Days(DIAS_PARA_MANIFESTAR)).FormatISODate();
        }
    }
    // O evento pode ter vindo sem a nota, quando ela entrou por um arquivo.
    const DataSet evento = database.Execute("SELECT m.ts_evento FROM compra c JOIN manifesto_evento m" + da_compra + " AND m.tipo IN " + CANCELAMENTOS +
        " AND m.cstat IN " + REGISTRADOS + " ORDER BY m.id LIMIT 1");
    if (!evento.linhas.empty()) {
        nota.cancelada = true;
        nota.confirmavel = false;
        nota.cancelada_em = evento.linhas[0][0].Left(10);
    }
    return nota;
}

wxString ClassManifesto::DaCompra::Aviso(void) const
{
    return !cancelada ? wxString() : L"O fornecedor cancelou esta nota na Sefaz" +
        (cancelada_em.empty() ? wxString(".") : " em " + DataNaTela(nlohmann::ordered_json(cancelada_em.utf8_string())) + ".");
}

wxString ClassManifesto::UltimaJustificativa(ClassDatabase& database, const wxString& nota)
{
    const DataSet dados = database.Execute("SELECT texto FROM manifesto_evento WHERE tipo = '" + wxString(NAO_REALIZADA) +
        "' AND id_manifesto = " + database.Escapar(nota) + " ORDER BY id DESC LIMIT 1");
    return dados.linhas.empty() ? wxString() : dados.linhas[0][0];
}

ClassManifesto::Consulta ClassManifesto::UltimaConsulta(ClassDatabase& database, const wxString& empresa)
{
    const DataSet dados = database.Execute("SELECT n.ts_consulta, CASE WHEN n.servidor = '' AND n.ts_liberada > " + database.SqlAgora() +
        " THEN n.ts_liberada END, n.ult_nsu FROM manifesto_nsu n WHERE n.u_delete IS NULL AND n.id_empresa = " + database.Escapar(empresa) +
        " AND n.ts_consulta IS NOT NULL ORDER BY n.ts_consulta DESC, n.id DESC LIMIT 1");
    if (dados.linhas.empty()) {
        return Consulta();
    }
    const std::vector<wxString>& l = dados.linhas[0];
    return { Hora(l[0]), l[1].empty() ? wxString() : Hora(l[1]), l[2] };
}

// ---- Distribuicao

ClassManifesto::Controle ClassManifesto::AbrirControle(const Conexao& conexao)
{
    const wxString servidor = database.Escapar(conexao.sefaz.EnderecoSimulador());
    const wxString consulta = "SELECT id, ts_liberada, ult_nsu, max_nsu FROM manifesto_nsu WHERE" + conexao.Filtro() + " AND servidor = " + servidor +
        " ORDER BY id LIMIT 1";
    DataSet dados = database.Execute(consulta);
    if (dados.linhas.empty()) {
        database.Execute("INSERT INTO manifesto_nsu(id_empresa, ambiente, servidor, u_insert, ts_insert) VALUES(" + conexao.empresa +
            wxString::Format(", %d, ", conexao.sefaz.Ambiente()) + servidor + ", " + Usuario() + ", " + database.SqlAgora() + ")");
        dados = database.Execute(consulta);
    }
    Controle controle;
    controle.id = dados.linhas.at(0)[0];
    controle.liberada = dados.linhas[0][1];
    dados.linhas[0][2].ToLongLong(&controle.ultimo);
    dados.linhas[0][3].ToLongLong(&controle.maior);
    return controle;
}

void ClassManifesto::Bloquear(const Conexao& conexao)
{
    const Controle controle = AbrirControle(conexao);
    database.Execute("UPDATE manifesto_nsu SET ts_liberada = " + database.Escapar((Agora() + wxTimeSpan::Hour()).FormatISOCombined(' ')) + ", " +
        ClassEmissorNFe::Edicao(database) + " WHERE id = " + controle.id);
}

ClassManifesto::Resultado ClassManifesto::Distribuir(const wxString& empresa)
{
    Conexao conexao = Conectar(empresa);
    ClassSefaz& sefaz = conexao.sefaz;
    Controle controle = AbrirControle(conexao);
    if (!sefaz.Simulador() && controle.liberada > Agora().FormatISOCombined(' ')) {
        throw ERPException(wxString::Format(L"A Sefaz só atende outra busca desta empresa a partir de %s. Quando não há mais nada para entregar, ela pede uma "
            L"hora de intervalo, e bloqueia por mais uma hora quem insiste.", Hora(controle.liberada)));
    }

    Contagem contagem;
    bool recomecou = false;
    const auto parou = [&](const wxString& motivo) {
        const wxString recebido = contagem.Texto();
        return Resultado{ false, motivo + (recebido.empty() ? wxString() : L"\n\nAntes disso, " + recebido + L" A próxima busca continua de onde parou.") +
            contagem.Aviso() };
    };
    for (;;) {
        const ClassSefaz::Resposta resposta = sefaz.Distribuir(conexao.documento, "<distNSU><ultNSU>" +
            wxString::Format("%015lld", controle.ultimo).utf8_string() + "</ultNSU></distNSU>");
        if (!resposta.erro.empty()) {
            return parou(L"A busca não foi concluída.\n\n" + resposta.erro);
        }
        if (resposta.cstat == NSU_MAIOR && sefaz.Simulador() && controle.ultimo && !recomecou) { // os dados dele foram apagados
            recomecou = true;
            controle.ultimo = 0;
            database.Execute("UPDATE manifesto_nsu SET ult_nsu = 0, max_nsu = 0, " + ClassEmissorNFe::Edicao(database) + " WHERE id = " + controle.id);
            continue;
        }
        if (!Um(resposta.cstat, { 137, 138 })) {
            if (resposta.cstat == BLOQUEADO) {
                Bloquear(conexao);
            }
            return parou(L"A Sefaz não aceitou a busca:\n\n" + resposta.Texto() + (resposta.cstat == BLOQUEADO ?
                L"\n\nEspere uma hora antes de buscar de novo. Outro programa pode estar buscando as notas desta empresa." : L""));
        }

        long long ultimo = controle.ultimo, maior = controle.maior;
        ClassSefaz::Tag(resposta.xml, "ultNSU").ToLongLong(&ultimo);
        ClassSefaz::Tag(resposta.xml, "maxNSU").ToLongLong(&maior);
        const std::vector<Documento> documentos = Abrir(resposta.xml, contagem);
        for (const Documento& documento : documentos) {
            ultimo = std::max(ultimo, documento.nsu);
        }
        const bool avancou = ultimo > controle.ultimo;
        ultimo = std::max(ultimo, controle.ultimo);
        const bool acabou = resposta.cstat == 137 || ultimo >= maior || !avancou; // sem avancar, o pedido seria sempre o mesmo

        Contagem deste = contagem;
        Transacao transacao(database);
        const DataSet mudou = database.Execute("UPDATE manifesto_nsu SET " + wxString::Format("ult_nsu = %lld, max_nsu = %lld, ", ultimo, maior) +
            "ts_consulta = " + database.SqlAgora() + ", ts_liberada = " +
            (acabou ? database.Escapar((Agora() + wxTimeSpan::Hour()).FormatISOCombined(' ')) : wxString("NULL")) + ", " +
            ClassEmissorNFe::Edicao(database) + " WHERE id = " + controle.id + wxString::Format(" AND ult_nsu = %lld", controle.ultimo));
        if (avancou && mudou.linhas_afetadas == 0) {
            throw ERPException(L"Outro computador está buscando as notas desta empresa agora. Espere um pouco e pesquise de novo.");
        }
        Guardar(conexao, documentos, deste);
        transacao.Confirmar();
        contagem = deste;
        controle.ultimo = ultimo;
        controle.maior = maior;
        if (acabou) {
            break;
        }
    }
    const wxString recebido = contagem.Texto();
    return { true, recebido.empty() ? wxString(L"Não há notas novas na Sefaz.") : "A busca terminou: " + recebido + contagem.Aviso() };
}

wxString ClassManifesto::Contagem::Texto(void) const
{
    std::vector<wxString> partes;
    const auto por = [&](int quantos, const wxString& um, const wxString& varios) {
        if (quantos) {
            partes.push_back(Plural(quantos, um, varios));
        }
    };
    por(novas, "nota nova", "notas novas");
    por(completas, "XML completo", "XMLs completos");
    por(canceladas, "nota cancelada", "notas canceladas");
    por(eventos, "outro evento", "outros eventos");
    por(ignorados, L"documento que o ERP não usa", L"documentos que o ERP não usa");
    wxString texto;
    for (size_t i = 0; i < partes.size(); i++) {
        texto += (i == 0 ? "" : i + 1 == partes.size() ? " e " : ", ") + partes[i];
    }
    return texto.empty() ? texto : texto + ".";
}

wxString ClassManifesto::Contagem::Aviso(void) const
{
    static const size_t MAXIMO_COMPRAS = 10; // para a mensagem caber na tela
    wxString texto;
    for (size_t i = 0; i < compras.size() && i < MAXIMO_COMPRAS; i++) {
        texto += "\n- " + compras[i];
    }
    if (compras.size() > MAXIMO_COMPRAS) {
        texto += wxString::Format(L"\n- e mais %zu", compras.size() - MAXIMO_COMPRAS);
    }
    return texto.empty() ? texto : L"\n\nAtenção: o fornecedor cancelou a nota destas entradas de compra:" + texto;
}

// Cada um vem compactado (gzip) e em base64.
std::vector<ClassManifesto::Documento> ClassManifesto::Abrir(const std::string& resposta, Contagem& contagem)
{
    std::vector<Documento> documentos;
    const LeitorNFe::Documento xml(resposta);
    for (const LeitorNFe::Grupo& grupo : xml.Achar("loteDistDFeInt").Filhos("docZip")) {
        Documento documento;
        grupo.Atributo("NSU").ToLongLong(&documento.nsu);
        const wxLogNull sem_log;
        const wxMemoryBuffer compactado = wxBase64Decode(grupo.Texto(), wxBase64DecodeMode_SkipWS);
        wxMemoryInputStream entrada(compactado.GetData(), compactado.GetDataLen());
        wxZlibInputStream aberto(entrada, wxZLIB_GZIP);
        char bloco[16384];
        while (aberto.Read(bloco, sizeof(bloco)).LastRead() > 0 && documento.xml.size() <= MAXIMO_DOCUMENTO) {
            documento.xml.append(bloco, aberto.LastRead());
        }
        if (aberto.GetLastError() != wxSTREAM_EOF) { // com defeito: a resposta inteira continua em webservice_log
            documento.xml.clear();
        }
        documentos.push_back(std::move(documento));
    }
    return documentos;
}

struct ClassManifesto::NotaLida
{
    wxString chave, papel, situacao, cpf_cnpj, nome, ie, tipo_nf, emissao, valor, protocolo, autorizacao;
    bool completa = false;
};

struct ClassManifesto::EventoLido
{
    wxString chave, autor, tipo, sequencia, descricao, quando, texto, protocolo, cstat, motivo;
};

// Le uma nota ou um evento, completo ou so o resumo. Devolve false se nao for nenhum dos dois: a distribuicao tambem pode
// trazer o que o ERP nao usa. Nao confere com o schema: ela mesma ja traz o CNPJ com letras, e o schema dela ainda nao aceita.
bool ClassManifesto::Entender(const Documento& documento, const wxString& empresa, NotaLida& nota, EventoLido& evento)
{
    using LeitorNFe::Grupo;
    const auto documento_de = [](const Grupo& grupo) {
        const wxString cnpj = grupo.Texto("CNPJ");
        return cnpj.empty() ? grupo.Texto("CPF") : cnpj;
    };
    const auto numero = [](const wxString& texto) { // com ponto, como vai para o banco
        Decimal valor;
        return Decimal::Ler(texto, valor) ? texto : wxString();
    };
    const LeitorNFe::Documento xml(documento.xml);
    if (const Grupo resumo = xml.Achar("resNFe"); resumo.Existe()) {
        const wxString situacao = resumo.Texto("cSitNFe");
        nota = { resumo.Texto("chNFe"), "D", situacao == "2" ? "D" : situacao == "3" ? "C" : "A", documento_de(resumo), resumo.Texto("xNome"),
            resumo.Texto("IE"), resumo.Texto("tpNF"), DataHora(resumo.Texto("dhEmi")), numero(resumo.Texto("vNF")), resumo.Texto("nProt"),
            DataHora(resumo.Texto("dhRecbto")) };
        return nota.chave.length() == 44;
    }
    if (xml.Achar("nfeProc").Existe()) {
        const LeitorNFe::Nota lida(documento.xml);
        const wxString cstat = lida.protocolo.Texto("cStat");
        nota = { lida.chave, documento_de(lida.dest) == empresa ? "D" : documento_de(lida.nota.Abrir("transp/transporta")) == empresa ? "T" : "O",
            cstat == "110" || cstat == "301" || cstat == "302" || cstat == "303" ? "D" : cstat == "101" || cstat == "151" ? "C" : "A",
            documento_de(lida.emit), lida.emit.Texto("xNome"), lida.emit.Texto("IE"), lida.ide.Texto("tpNF"), DataHora(lida.ide.Texto("dhEmi")),
            numero(lida.total.Texto("ICMSTot/vNF")), lida.protocolo.Texto("nProt"), DataHora(lida.protocolo.Texto("dhRecbto")), true };
        return true;
    }
    if (const Grupo resumo = xml.Achar("resEvento"); resumo.Existe()) {
        evento = { resumo.Texto("chNFe"), documento_de(resumo), resumo.Texto("tpEvento"), resumo.Texto("nSeqEvento"), resumo.Texto("xEvento"),
            DataHora(resumo.Texto("dhRecbto")), wxString(), resumo.Texto("nProt"), "135", wxString() };
    }
    else if (xml.Achar("procEventoNFe").Existe()) {
        const Grupo pedido = xml.Achar("evento").Abrir("infEvento"), retorno = xml.Achar("retEvento").Abrir("infEvento"),
            detalhe = pedido.Abrir("detEvento");
        const wxString descricao = retorno.Texto("xEvento"), correcao = detalhe.Texto("xCorrecao"), cstat = retorno.Texto("cStat");
        evento = { pedido.Texto("chNFe"), documento_de(pedido), pedido.Texto("tpEvento"), pedido.Texto("nSeqEvento"),
            descricao.empty() ? detalhe.Texto("descEvento") : descricao, DataHora(retorno.Texto("dhRegEvento")),
            correcao.empty() ? detalhe.Texto("xJust") : correcao, retorno.Texto("nProt"), cstat.IsNumber() ? cstat : wxString("135"),
            retorno.Texto("xMotivo") };
    }
    return evento.chave.length() == 44 && evento.tipo.length() == 6 && evento.sequencia.IsNumber() && !evento.sequencia.empty();
}

void ClassManifesto::Guardar(const Conexao& conexao, const std::vector<Documento>& documentos, Contagem& contagem)
{
    for (const Documento& documento : documentos) {
        NotaLida nota;
        EventoLido evento;
        bool entendeu = false;
        try {
            entendeu = !documento.xml.empty() && Entender(documento, conexao.documento, nota, evento);
        }
        catch (const ERPException&) { // um documento com defeito nao pode impedir os outros
        }
        if (!entendeu) {
            contagem.ignorados++;
        }
        else if (!nota.chave.empty()) {
            Guardar(conexao, documento, nota, contagem);
        }
        else {
            Guardar(conexao, documento, evento, contagem);
        }
    }
}

void ClassManifesto::Guardar(const Conexao& conexao, const Documento& documento, const NotaLida& nota, Contagem& contagem)
{
    const auto valor = [&](const wxString& texto, size_t maximo) { return OuNulo(database, texto.Left(maximo)); };
    const wxString chave = database.Escapar(nota.chave), da_nota = " WHERE" + conexao.Filtro() + " AND chave = " + chave;
    // O cancelamento vem em outro documento, que pode ter chegado antes.
    const bool cancelada = !database.Execute("SELECT 1 FROM manifesto_evento" + da_nota + " AND tipo IN " + CANCELAMENTOS + " LIMIT 1").linhas.empty();
    const wxString situacao = cancelada ? wxString("C") : nota.situacao;
    const wxString xml = Blob(documento.xml), nsu = documento.nsu ? wxString::Format("%lld", documento.nsu) : wxString("NULL");
    const wxString do_xml = nota.completa ? "xml = " + xml + ", tem_xml = 1, ts_download = " + database.SqlAgora() + ", papel = '" + nota.papel + "', " : wxString();

    const DataSet existente = database.Execute("SELECT id, tem_xml, situacao FROM manifesto" + da_nota + " ORDER BY id LIMIT 1");
    if (!existente.linhas.empty()) {
        const bool falta = existente.linhas[0][1] != "1"; // o que ja foi baixado fica como esta
        database.Execute("UPDATE manifesto SET " + (falta ? do_xml : wxString()) + (nota.completa ? wxString() : "xml_resumo = COALESCE(xml_resumo, " + xml + "), ") +
            (situacao == "A" ? wxString() : "situacao = '" + situacao + "', ") + "nsu = COALESCE(" + nsu + ", nsu), " + ClassEmissorNFe::Edicao(database) +
            " WHERE id = " + existente.linhas[0][0]);
        contagem.completas += falta && nota.completa;
        if (situacao == "C" && existente.linhas[0][2] != "C") {
            AvisarCompra(conexao, nota.chave, contagem);
        }
        return;
    }
    long serie = 0, numero = 0;
    nota.chave.Mid(22, 3).ToLong(&serie);
    nota.chave.Mid(25, 9).ToLong(&numero);
    database.Execute("INSERT INTO manifesto(id_empresa, ambiente, chave, nsu, papel, situacao, tem_xml, ts_download, cpf_cnpj, nome, ie, tipo_nf, modelo, "
        "serie, numero, data_emissao, valor, protocolo, ts_autorizacao, xml, xml_resumo, u_insert, ts_insert) VALUES(" + conexao.empresa +
        wxString::Format(", %d, ", conexao.sefaz.Ambiente()) + chave + ", " + nsu + ", '" + nota.papel + "', '" + situacao + "', " +
        (nota.completa ? "1, " + database.SqlAgora() : wxString("0, NULL")) + ", " + valor(nota.cpf_cnpj, 14) + ", " + valor(nota.nome, 100) + ", " +
        valor(nota.ie, 20) + ", " + (nota.tipo_nf == "0" || nota.tipo_nf == "1" ? nota.tipo_nf : wxString("NULL")) + ", " +
        valor(nota.chave.Mid(20, 2), 2) + wxString::Format(", %ld, %ld, ", serie, numero) + valor(nota.emissao, 10) + ", " + valor(nota.valor, 30) + ", " +
        valor(nota.protocolo, 20) + ", " + valor(nota.autorizacao, 19) + ", " + (nota.completa ? xml : wxString("NULL")) + ", " +
        (nota.completa ? wxString("NULL") : xml) + ", " + Usuario() + ", " + database.SqlAgora() + ")");
    const wxString id = wxString::Format("%lld", database.UltimoId());
    database.Execute("UPDATE manifesto_evento SET id_manifesto = " + id + da_nota + " AND id_manifesto IS NULL");
    contagem.novas++;
    contagem.completas += nota.completa;
    if (situacao == "C" && !cancelada) { // senao, o aviso ja saiu com o evento
        AvisarCompra(conexao, nota.chave, contagem);
    }
}

void ClassManifesto::AvisarCompra(const Conexao& conexao, const wxString& chave, Contagem& contagem) const
{
    for (const std::vector<wxString>& linha : database.Execute("SELECT c.id, c.numero, p.nome, c.situacao FROM compra c LEFT JOIN pessoa p ON p.id = c.id_fornecedor "
        "WHERE c.u_delete IS NULL AND c.id_empresa = " + conexao.empresa + " AND c.chave = " + database.Escapar(chave)).linhas) {
        contagem.compras.push_back(wxString::Format(L"compra %s, nota %s de %s", linha[0], linha[1], linha[2]) + (linha[3] == "E" ? wxString(L", já efetivada") : wxString()));
    }
}

void ClassManifesto::Guardar(const Conexao& conexao, const Documento& documento, const EventoLido& evento, Contagem& contagem)
{
    const auto valor = [&](const wxString& texto, size_t maximo) { return OuNulo(database, texto.Left(maximo)); };
    const wxString chave = database.Escapar(evento.chave), tipo = database.Escapar(evento.tipo), da_nota = " WHERE" + conexao.Filtro() + " AND chave = " + chave;
    const DataSet nota = database.Execute("SELECT id, situacao, ts_manifestacao FROM manifesto" + da_nota + " ORDER BY id LIMIT 1");
    const wxString id = nota.linhas.empty() ? wxString("NULL") : nota.linhas[0][0];
    const wxString xml = Blob(documento.xml), nsu = documento.nsu ? wxString::Format("%lld", documento.nsu) : wxString("NULL");
    // So conta como registrado o que tem retorno: o que ficou sem resposta recebe o dele aqui, e o recusado fica no historico.
    const DataSet existente = database.Execute("SELECT id FROM manifesto_evento" + da_nota + " AND tipo = " + tipo + " AND sequencia = " + evento.sequencia +
        " AND (cstat IS NULL OR cstat IN " + REGISTRADOS + ") ORDER BY cstat IS NULL, id LIMIT 1");
    if (!existente.linhas.empty()) {
        database.Execute("UPDATE manifesto_evento SET cstat = " + valor(evento.cstat, 3) + ", motivo = COALESCE(" + valor(evento.motivo, 255) +
            ", motivo), protocolo = COALESCE(" + valor(evento.protocolo, 20) + ", protocolo), texto = COALESCE(" + OuNulo(database, evento.texto) +
            ", texto), ts_evento = COALESCE(" + valor(evento.quando, 19) + ", ts_evento), nsu = " + nsu + ", xml = " + xml + ", " +
            ClassEmissorNFe::Edicao(database) + " WHERE id = " + existente.linhas[0][0]);
    }
    else {
        database.Execute("INSERT INTO manifesto_evento(id_manifesto, id_empresa, ambiente, chave, nsu, tipo, sequencia, descricao, ts_evento, texto, protocolo, "
            "cstat, motivo, xml, u_insert, ts_insert) VALUES(" + id + ", " + conexao.empresa + wxString::Format(", %d, ", conexao.sefaz.Ambiente()) + chave +
            ", " + nsu + ", " + tipo + ", " + evento.sequencia + ", " + valor(evento.descricao, 100) + ", " + valor(evento.quando, 19) + ", " +
            OuNulo(database, evento.texto) + ", " + valor(evento.protocolo, 20) + ", " + valor(evento.cstat, 3) + ", " + valor(evento.motivo, 255) + ", " +
            xml + ", " + Usuario() + ", " + database.SqlAgora() + ")");
        (EhCancelamento(evento.tipo) && !nota.linhas.empty() ? contagem.canceladas : contagem.eventos)++;
        if (EhCancelamento(evento.tipo) && (nota.linhas.empty() || nota.linhas[0][1] != "C")) {
            AvisarCompra(conexao, evento.chave, contagem);
        }
    }
    if (nota.linhas.empty()) {
        return;
    }
    if (EhCancelamento(evento.tipo) && nota.linhas[0][1] != "C") {
        database.Execute("UPDATE manifesto SET situacao = 'C', " + ClassEmissorNFe::Edicao(database) + " WHERE id = " + id);
    }
    if (EhManifestacao(evento.tipo) && evento.autor == conexao.documento && evento.quando > nota.linhas[0][2]) { // feita em outro programa
        database.Execute("UPDATE manifesto SET manifestacao = " + tipo + ", ts_manifestacao = " + valor(evento.quando, 19) + ", " +
            ClassEmissorNFe::Edicao(database) + " WHERE id = " + id);
    }
}

// ---- Manifestacao

ClassManifesto::Resultado ClassManifesto::Resumir(const std::vector<Passo>& passos, size_t total, const wxString& varias)
{
    size_t certas = 0;
    std::vector<wxString> feitos, falhas;
    for (const Passo& passo : passos) {
        certas += passo.falha.empty();
        if (!passo.feito.empty()) {
            feitos.push_back(passo.feito);
        }
        if (!passo.falha.empty()) {
            falhas.push_back(passo.falha);
        }
    }
    wxString mensagem;
    const auto por = [&](const std::vector<wxString>& textos) {
        static const size_t MAXIMO_LINHAS = 10;
        for (size_t i = 0; i < std::min(textos.size(), MAXIMO_LINHAS); i++) {
            mensagem += (mensagem.empty() ? "" : "\n\n") + textos[i];
        }
        if (textos.size() > MAXIMO_LINHAS) {
            mensagem += wxString::Format(L"\n\nE mais %zu.", textos.size() - MAXIMO_LINHAS);
        }
    };
    if (total == 1) {
        por(feitos);
    }
    else {
        mensagem = wxString::Format(varias, certas, total);
        for (const Passo& passo : passos) { // o que deu certo com uma ressalva
            if (passo.falha.empty() && passo.feito.Contains("\n")) {
                falhas.push_back(passo.feito);
            }
        }
    }
    por(falhas);
    if (passos.size() < total) {
        mensagem += L"\n\nAs outras notas não foram enviadas.";
    }
    return { certas == total, mensagem };
}

ClassManifesto::Resultado ClassManifesto::Manifestar(const std::vector<wxString>& notas, const wxString& tipo, const wxString& digitado)
{
    if (!EhManifestacao(tipo) || notas.empty()) {
        throw ERPException(L"Escolha as notas e o tipo da manifestação.");
    }
    const wxString justificativa = tipo == NAO_REALIZADA ? ClassXmlNFe::Limpar(digitado) : wxString();
    if (tipo == NAO_REALIZADA && (justificativa.length() < MINIMO || justificativa.length() > MAXIMO)) {
        throw ERPException(wxString::Format(L"O motivo precisa ter de %zu a %zu letras, e tem %zu.", MINIMO, MAXIMO, justificativa.length()));
    }
    std::map<wxString, Conexao> abertas;
    std::vector<Passo> passos;
    for (const wxString& id : notas) {
        const Nota nota = Ler(id);
        Conexao& conexao = Conectar(nota.empresa, abertas);
        Passo passo = Enviar(conexao, nota, tipo, justificativa);
        if (passo.falha.empty() && !nota.tem_xml && nota.situacao == "A" && tipo != DESCONHECIMENTO) {
            // O download pela chave tem limite. O que passar dele vem na proxima busca.
            const Passo baixado = !conexao.sefaz.Simulador() && PedidosNaHora(conexao) >= POR_HORA ? Passo{ L"O XML completo vem na próxima busca." } :
                BaixarUma(conexao, nota);
            passo.feito += baixado.falha.empty() ? wxString(L" O XML completo foi baixado.") : "\n" + baixado.falha;
        }
        passos.push_back(passo);
        if (passo.parar) {
            break;
        }
    }
    return Resumir(passos, notas.size(), Nome(tipo) + L" registrada em %zu de %zu notas.");
}

ClassManifesto::Passo ClassManifesto::Enviar(Conexao& conexao, const Nota& nota, const wxString& tipo, const wxString& justificativa)
{
    const auto recusar = [&](const wxString& motivo) { return Passo{ nota.Nome() + ": " + motivo }; };
    const bool final = nota.manifestacao != "0" && nota.manifestacao != CIENCIA;
    if (nota.papel != "D") {
        return recusar(L"só o destinatário se manifesta, e nesta nota a empresa não é o destinatário.");
    }
    if (nota.manifestacao == tipo) {
        return recusar(L"já tem esta manifestação.");
    }
    if (tipo == CIENCIA && final) {
        return recusar(L"já tem a manifestação final, e a ciência só pode vir antes dela.");
    }
    if (nota.situacao != "A" && (tipo == CIENCIA || tipo == DESCONHECIMENTO)) {
        return recusar(nota.situacao == "C" ? L"está cancelada, e a Sefaz não aceita esta manifestação." : L"foi denegada, e a Sefaz não aceita esta manifestação.");
    }
    const wxString do_tipo = " FROM manifesto_evento WHERE u_delete IS NULL AND id_manifesto = " + nota.id + " AND tipo = '" + tipo + "'";
    const DataSet pendente = database.Execute("SELECT id, HEX(xml)" + do_tipo + " AND cstat IS NULL ORDER BY id DESC LIMIT 1");
    const int maximo = tipo == CIENCIA ? 1 : 2; // de cada tipo, conforme a NT 2020.001
    long sequencia = 1;
    database.Execute("SELECT COALESCE(MAX(sequencia), 0) + 1" + do_tipo + " AND cstat IN " + REGISTRADOS).linhas.at(0)[0].ToLong(&sequencia);
    for (bool reenviar = !pendente.linhas.empty(); ; reenviar = false, sequencia++) {
        wxString evento;
        std::string pedido;
        if (reenviar) {
            evento = pendente.linhas[0][0];
            pedido = DeHexadecimal(pendente.linhas[0][1]);
        }
        else {
            if (sequencia > maximo) {
                return recusar(L"esta manifestação já foi registrada o máximo de vezes que a Sefaz aceita.");
            }
            pedido = Montar(conexao, nota, tipo, static_cast<int>(sequencia), justificativa);
            database.Execute("INSERT INTO manifesto_evento(id_manifesto, id_empresa, ambiente, chave, tipo, sequencia, descricao, ts_evento, texto, xml, u_insert, "
                "ts_insert) VALUES(" + nota.id + ", " + nota.empresa + wxString::Format(", %d, ", conexao.sefaz.Ambiente()) + database.Escapar(nota.chave) +
                ", '" + tipo + wxString::Format("', %ld, ", sequencia) + database.Escapar(Nome(tipo)) + ", " + database.SqlAgora() + ", " +
                OuNulo(database, justificativa) + ", " + Blob(pedido) + ", " + Usuario() + ", " + database.SqlAgora() + ")");
            evento = wxString::Format("%lld", database.UltimoId());
        }

        const ClassSefaz::Resposta resposta = conexao.sefaz.Evento(pedido, evento, wxString());
        if (!resposta.enviou) {
            if (!reenviar) {
                database.Execute("UPDATE manifesto_evento SET u_delete = " + wxString::Format("%lld", database.Usuario()) + ", ts_delete = " +
                    database.SqlAgora() + " WHERE id = " + evento);
            }
            Passo passo = recusar(L"a manifestação não foi enviada. " + resposta.erro);
            passo.parar = true;
            return passo;
        }
        if (!resposta.erro.empty()) {
            Passo passo = recusar(L"ainda não dá para saber se a Sefaz registrou a manifestação. Repita daqui a pouco: o ERP envia a mesma, e não outra. " + resposta.erro);
            passo.parar = true;
            return passo;
        }
        if (Um(resposta.cstat, { 135, 136, 155 })) {
            return Registrada(nota, tipo, evento, pedido, resposta);
        }
        if (resposta.cstat == DUPLICADO && (reenviar || !final)) { // a que ficou sem resposta, ou a de outro programa
            return Registrada(nota, tipo, evento, pedido, resposta);
        }
        database.Execute("UPDATE manifesto_evento SET cstat = " + wxString::Format("%d", resposta.cstat) + ", motivo = " +
            database.Escapar(resposta.xmotivo.Left(255)) + ", " + ClassEmissorNFe::Edicao(database) + " WHERE id = " + evento);
        if (resposta.cstat == DUPLICADO && sequencia < maximo) { // outro programa ja usou esta sequencia, e depois mudou
            continue;
        }
        Passo passo = recusar(L"a Sefaz não aceitou. " + resposta.Texto());
        passo.parar = Um(resposta.cstat, { 108, 109, BLOQUEADO }); // o servico esta parado, ou bloqueou a empresa
        return passo;
    }
}

ClassManifesto::Passo ClassManifesto::Registrada(const Nota& nota, const wxString& tipo, const wxString& evento, const std::string& pedido,
    const ClassSefaz::Resposta& resposta)
{
    const std::string retorno = ClassSefaz::Elemento(resposta.xml, "retEvento");
    const bool duplicada = resposta.cstat == DUPLICADO;
    const wxString protocolo = duplicada ? wxString() : ClassSefaz::Tag(retorno, "nProt");
    if (!duplicada && ClassSefaz::Tag(retorno, "chNFe") != nota.chave) {
        throw ERPException(L"A Sefaz respondeu que a manifestação foi registrada, mas a resposta é de outra nota. Tente de novo.");
    }
    const wxString registrada = duplicada ? wxString() : DataHora(ClassSefaz::Tag(retorno, "dhRegEvento"));
    const wxString quando = registrada.empty() ? database.SqlAgora() : database.Escapar(registrada);
    Transacao transacao(database);
    database.Execute("UPDATE manifesto_evento SET cstat = " + wxString::Format("%d", resposta.cstat) + ", motivo = " +
        database.Escapar(resposta.xmotivo.Left(255)) + ", protocolo = " + OuNulo(database, protocolo.Left(20)) + ", ts_evento = " + quando +
        (duplicada ? wxString() : ", xml = " + Blob("<?xml version=\"1.0\" encoding=\"UTF-8\"?><procEventoNFe xmlns=\"" + std::string(NAMESPACE) +
            "\" versao=\"1.00\">" + pedido + retorno + "</procEventoNFe>")) + ", " + ClassEmissorNFe::Edicao(database) + " WHERE id = " + evento);
    database.Execute("UPDATE manifesto SET manifestacao = '" + tipo + "', ts_manifestacao = " + quando + ", " + ClassEmissorNFe::Edicao(database) +
        " WHERE id = " + nota.id);
    transacao.Confirmar();
    return { wxString(), nota.Nome() + ": " + (duplicada ? wxString(L"a manifestação já estava registrada na Sefaz.") :
        L"manifestação registrada na Sefaz, com o protocolo " + protocolo + ".") };
}

// Na forma canonica, para ser assinado como esta.
std::string ClassManifesto::Montar(const Conexao& conexao, const Nota& nota, const wxString& tipo, int sequencia, const wxString& justificativa) const
{
    wxString fuso;
    const wxDateTime quando = ClassNFe::Agora(conexao.sefaz.UF(), fuso);
    const std::string codigo = tipo.utf8_string(), chave = nota.chave.utf8_string(), tag = conexao.documento.length() == 11 ? "CPF" : "CNPJ";
    const std::string descricao = tipo == CONFIRMACAO ? "Confirmacao da Operacao" : tipo == CIENCIA ? "Ciencia da Operacao" : // como no schema
        tipo == DESCONHECIMENTO ? "Desconhecimento da Operacao" : "Operacao nao Realizada";
    const std::string info = std::string("<infEvento xmlns=\"") + NAMESPACE + "\" Id=\"ID" + codigo + chave +
        wxString::Format("%02d", sequencia).utf8_string() + "\"><cOrgao>91</cOrgao><tpAmb>" + std::to_string(conexao.sefaz.Ambiente()) + "</tpAmb><" + tag +
        ">" + conexao.documento.utf8_string() + "</" + tag + "><chNFe>" + chave + "</chNFe><dhEvento>" + (quando.FormatISOCombined() + fuso).utf8_string() +
        "</dhEvento><tpEvento>" + codigo + "</tpEvento><nSeqEvento>" + std::to_string(sequencia) +
        "</nSeqEvento><verEvento>1.00</verEvento><detEvento versao=\"1.00\"><descEvento>" + descricao + "</descEvento>" +
        (justificativa.empty() ? std::string() : "<xJust>" + ClassXmlNFe::Escapar(justificativa.utf8_string()) + "</xJust>") + "</detEvento></infEvento>";
    const std::string evento = ClassEmissorNFe::Assinar("evento", " versao=\"1.00\"", info, conexao.sefaz.Certificado());
    if (nota.chave.IsNumber() && conexao.documento.IsNumber()) { // o schema dos eventos ainda nao aceita o CNPJ com letras
        ClassXmlNFe::ConferirNoEsquema(ClassSefaz::Lote(evento, "1"), "envConfRecebto_v1.00.xsd");
    }
    return evento;
}

// ---- Download

int ClassManifesto::PedidosNaHora(const Conexao& conexao) const
{
    long pedidos = 0;
    database.Execute("SELECT COUNT(*) FROM webservice_log WHERE id_empresa = " + conexao.empresa + " AND servico = 'NFeDistribuicaoDFe' AND ts_request > " +
        database.Escapar((Agora() - wxTimeSpan::Hour()).FormatISOCombined(' ')) + " AND INSTR(xml_request, X'" + ParaHexadecimal("<consChNFe>") +
        "') > 0").linhas.at(0)[0].ToLong(&pedidos);
    return static_cast<int>(pedidos);
}

ClassManifesto::Resultado ClassManifesto::Baixar(const std::vector<wxString>& notas)
{
    if (notas.empty()) {
        throw ERPException(L"Escolha as notas.");
    }
    std::map<wxString, Conexao> abertas;
    std::vector<Passo> passos;
    for (const wxString& id : notas) {
        const Nota nota = Ler(id);
        if (nota.tem_xml) {
            passos.push_back({ wxString(), nota.Nome() + L": o XML completo já estava gravado." });
            continue;
        }
        if (nota.papel == "D" && (nota.manifestacao == "0" || nota.manifestacao == DESCONHECIMENTO)) {
            passos.push_back({ nota.Nome() + L": a Sefaz só libera o XML completo depois da manifestação. A ciência da operação já basta." });
            continue;
        }
        if (nota.situacao != "A") {
            passos.push_back({ nota.Nome() + L": a Sefaz não entrega o XML de uma nota cancelada ou denegada." });
            continue;
        }
        Conexao& conexao = Conectar(nota.empresa, abertas);
        if (!conexao.sefaz.Simulador() && PedidosNaHora(conexao) >= POR_HORA) {
            passos.push_back({ nota.Nome() + wxString::Format(L": a Sefaz só aceita %d downloads por hora. Use Buscar na Sefaz, que traz todos de uma vez, ou "
                L"tente daqui a uma hora.", POR_HORA), wxString(), true });
            break;
        }
        passos.push_back(BaixarUma(conexao, nota));
        if (passos.back().parar) {
            break;
        }
    }
    return Resumir(passos, notas.size(), L"%zu de %zu notas com o XML completo.");
}

ClassManifesto::Passo ClassManifesto::BaixarUma(Conexao& conexao, const Nota& nota)
{
    const auto falhou = [&](const wxString& motivo, bool parar = false) { return Passo{ nota.Nome() + ": " + motivo, wxString(), parar }; };
    const ClassSefaz::Resposta resposta = conexao.sefaz.Distribuir(conexao.documento, "<consChNFe><chNFe>" + nota.chave.utf8_string() + "</chNFe></consChNFe>");
    if (!resposta.erro.empty()) {
        return falhou(L"o XML não foi baixado. " + resposta.erro, true);
    }
    if (resposta.cstat != 138) {
        if (resposta.cstat == BLOQUEADO) {
            Bloquear(conexao);
        }
        return falhou(L"o XML não foi baixado. " + resposta.Texto(), Um(resposta.cstat, { 108, 109, BLOQUEADO }));
    }
    Contagem contagem;
    const std::vector<Documento> documentos = Abrir(resposta.xml, contagem);
    Transacao transacao(database);
    Guardar(conexao, documentos, contagem);
    transacao.Confirmar();
    return Ler(nota.id).tem_xml ? Passo{ wxString(), nota.Nome() + ": o XML completo foi baixado." } :
        falhou(L"a Sefaz ainda só tem o resumo. O XML completo vem em uma das próximas buscas.");
}
