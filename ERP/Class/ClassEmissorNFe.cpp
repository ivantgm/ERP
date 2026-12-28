#include "ClassEmissorNFe.h"
#include "ClassNFe.h"
#include "ClassNotaFiscal.h"
#include "ClassXmlNFe.h"
#include "Util.h"
#include <algorithm>

static const char* const NAMESPACE = "http://www.portalfiscal.inf.br/nfe";

static bool Um(int codigo, std::initializer_list<int> opcoes)
{
    return std::find(opcoes.begin(), opcoes.end(), codigo) != opcoes.end();
}

wxString ClassEmissorNFe::Edicao(const ClassDatabase& database)
{
    return "u_edit = " + (database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL")) + ", ts_edit = " + database.SqlAgora();
}

ClassEmissorNFe::Dados ClassEmissorNFe::Ler(const wxString& nota) const
{
    const DataSet dados = database.Execute("SELECT id, situacao, id_empresa, modelo, chave, serie, numero, ambiente FROM nota_fiscal "
        "WHERE u_delete IS NULL AND id = " + database.Escapar(nota));
    if (dados.linhas.empty()) {
        throw ERPException(L"A nota não foi encontrada. Ela pode ter sido excluída.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    return { linha[0], linha[1], linha[2], linha[3], linha[4], linha[5], linha[6], linha[7] };
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Emitir(const wxString& nota)
{
    Dados dados = Ler(nota);
    if (dados.modelo != "55") {
        throw ERPException(L"O ERP ainda não emite a NFC-e, só a NF-e.");
    }
    if (dados.situacao == "A" || dados.situacao == "C") {
        throw ERPException(dados.situacao == "A" ? L"Esta nota já foi autorizada." : L"Esta nota foi cancelada.");
    }
    if (database.Execute("SELECT 1 FROM empresa WHERE utiliza_nfe = 1 AND id_pessoa = " + database.Escapar(dados.empresa)).linhas.empty()) {
        throw ERPException(L"A empresa da nota não emite NF-e. Se ela emite, marque Utiliza NF-e na aba Emissão de notas do cadastro dela.");
    }
    ClassSefaz sefaz(database, dados.empresa, executor);
    if (dados.situacao == "E") {
        const Arquivo arquivo = LerXML(database, dados.id);
        return Consultar(dados, sefaz, arquivo.xml, true);
    }
    const std::string nfe = Preparar(dados, sefaz);
    return Enviar(dados, sefaz, nfe);
}

// ---- Antes do envio

// Um numero so e novo se a nota ainda nao tem, ou se a empresa mudou a serie ou o ambiente.
void ClassEmissorNFe::Numerar(Dados& dados, const ClassSefaz& sefaz)
{
    const wxString empresa = database.Escapar(dados.empresa), ambiente = wxString::Format("%d", sefaz.Ambiente());
    // O update vem antes, para travar a empresa ate o fim da transacao: duas notas nao pegam o mesmo numero.
    database.Execute("UPDATE empresa SET numero_ult_nfe = COALESCE(numero_ult_nfe, 0) + 0, serie_nfe = COALESCE(serie_nfe, 1) WHERE id_pessoa = " + empresa);
    const DataSet da_empresa = database.Execute("SELECT serie_nfe, numero_ult_nfe FROM empresa WHERE id_pessoa = " + empresa);
    const wxString serie = da_empresa.linhas.at(0)[0];
    if (!dados.numero.empty() && dados.serie == serie && dados.ambiente == ambiente) {
        return;
    }
    long numero = 0;
    da_empresa.linhas[0][1].ToLong(&numero);
    const wxString desta_serie = "SELECT 1 FROM nota_fiscal WHERE id_empresa = " + empresa + " AND modelo = 55 AND serie = " + serie +
        " AND ambiente = " + ambiente + " AND numero = ";
    do { // pula os que outras notas do ERP ja usaram, se alguem voltou o ultimo numero da empresa
        numero++;
    } while (!database.Execute(desta_serie + wxString::Format("%ld LIMIT 1", numero)).linhas.empty());
    if (numero > 999999999) {
        throw ERPException(L"Os números desta série acabaram. Mude a série na aba Emissão de notas do cadastro da empresa.");
    }
    database.Execute("UPDATE empresa SET numero_ult_nfe = " + wxString::Format("%ld", numero) + " WHERE id_pessoa = " + empresa);
    dados.numero = wxString::Format("%ld", numero);
    dados.serie = serie;
    dados.ambiente = ambiente;
    dados.chave.clear();
}

std::string ClassEmissorNFe::Preparar(Dados& dados, const ClassSefaz& sefaz)
{
    ClassCadastro cadastro("nota_fiscal", database);
    const ClassCadastro::Json nota = cadastro.Ler(dados.id);
    ClassNotaFiscal(database).Conferir(nota);

    Transacao transacao(database);
    // Outra pessoa pode ter emitido agora mesmo.
    if (database.Execute("UPDATE nota_fiscal SET situacao = 'E', protocolo = NULL, cstat = NULL, motivo = NULL, ts_autorizacao = NULL, " + Edicao(database) +
            " WHERE id = " + dados.id + " AND situacao IN ('R', 'J')").linhas_afetadas != 1) {
        throw ERPException(L"A nota mudou de situação enquanto estava na tela. Abra de novo.");
    }
    const wxString chave_anterior = dados.chave;
    Numerar(dados, sefaz);

    ClassNFe::Emissao emissao;
    emissao.ambiente = sefaz.Ambiente();
    emissao.codigo_uf = sefaz.CodigoUF();
    dados.serie.ToInt(&emissao.serie);
    dados.numero.ToLong(&emissao.numero);
    // Com o mesmo numero, o mesmo codigo: a Sefaz reconhece a nota se um envio anterior tiver chegado.
    emissao.codigo = dados.chave.length() == 44 ? dados.chave.Mid(35, 8) : ClassNFe::NovoCodigo(emissao.numero);
    ClassNFe montagem(database, cadastro.Estrutura(), nota, emissao);
    const std::string nfe = Assinar("NFe", "", montagem.Montar(), sefaz.Certificado());
    ClassXmlNFe::ConferirNoEsquema(nfe);
    dados.chave = montagem.Chave();

    database.Execute("UPDATE nota_fiscal SET serie = " + dados.serie + ", numero = " + dados.numero + ", ambiente = " + dados.ambiente +
        ", chave = " + database.Escapar(dados.chave) + " WHERE id = " + dados.id);
    GravarXML(database, dados.id, wxString(), nfe);
    transacao.Confirmar();
    return nfe;
}

// A parte assinada chega na forma canonica, com o xmlns. Dentro do elemento, que ja tem o mesmo, ele sai dali.
std::string ClassEmissorNFe::Assinar(const std::string& nome, const std::string& atributos, const std::string& info, const ClassCertificado& certificado)
{
    const std::string xmlns = std::string(" xmlns=\"") + NAMESPACE + "\"";
    const size_t inicio = info.find(" Id=\"");
    const std::string id = info.substr(inicio + 5, info.find('"', inicio + 5) - inicio - 5);
    const std::string assinado = "<SignedInfo xmlns=\"http://www.w3.org/2000/09/xmldsig#\">"
        "<CanonicalizationMethod Algorithm=\"http://www.w3.org/TR/2001/REC-xml-c14n-20010315\"></CanonicalizationMethod>"
        "<SignatureMethod Algorithm=\"http://www.w3.org/2000/09/xmldsig#rsa-sha1\"></SignatureMethod>"
        "<Reference URI=\"#" + id + "\"><Transforms>"
        "<Transform Algorithm=\"http://www.w3.org/2000/09/xmldsig#enveloped-signature\"></Transform>"
        "<Transform Algorithm=\"http://www.w3.org/TR/2001/REC-xml-c14n-20010315\"></Transform></Transforms>"
        "<DigestMethod Algorithm=\"http://www.w3.org/2000/09/xmldsig#sha1\"></DigestMethod>"
        "<DigestValue>" + ClassCertificado::ResumoSHA1(info) + "</DigestValue></Reference></SignedInfo>";
    const std::string da_assinatura = " xmlns=\"http://www.w3.org/2000/09/xmldsig#\"";
    std::string dentro = assinado, sem_xmlns = info;
    dentro.erase(dentro.find(da_assinatura), da_assinatura.length());
    sem_xmlns.erase(sem_xmlns.find(xmlns), xmlns.length());
    return "<" + nome + xmlns + atributos + ">" + sem_xmlns + "<Signature" + da_assinatura + ">" + dentro + "<SignatureValue>" + certificado.Assinar(assinado) +
        "</SignatureValue><KeyInfo><X509Data><X509Certificate>" + certificado.Base64() + "</X509Certificate></X509Data></KeyInfo></Signature></" + nome + ">";
}

// ---- Envio e resposta

ClassEmissorNFe::Resultado ClassEmissorNFe::Enviar(const Dados& dados, ClassSefaz& sefaz, const std::string& nfe)
{
    const ClassSefaz::Resposta resposta = sefaz.Autorizar(nfe, dados.id);
    if (!resposta.enviou) { // nem chegou la: a nota volta a poder ser mudada, e guarda o numero
        Mudar(dados, dados.situacao == "J" ? "J" : "R", resposta);
        return { false, L"A nota não foi enviada.\n\n" + resposta.erro };
    }
    if (!resposta.erro.empty() || Um(resposta.cstat, { 103, 105, 204, 999 })) {
        // Sem resposta certa, ou ja estava la: a consulta diz como ficou.
        return Consultar(dados, sefaz, nfe, false);
    }
    if (Um(resposta.cstat, { 100, 150 })) {
        return Autorizada(dados, nfe, ClassSefaz::Elemento(resposta.xml, "protNFe"));
    }
    if (Um(resposta.cstat, { 108, 109, 656 })) { // parada, ou pedidos demais: nada foi processado
        Mudar(dados, dados.situacao == "J" ? "J" : "R", resposta);
        return { false, L"A Sefaz não está recebendo notas agora. A nota não foi enviada, e você pode tentar de novo mais tarde.\n\n" + resposta.Texto() };
    }
    // Numero de outra nota, inutilizado ou denegado: este nao serve mais.
    return Rejeitada(dados, resposta, Um(resposta.cstat, { 110, 205, 206, 301, 302, 303, 539 }));
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Consultar(const Dados& dados, ClassSefaz& sefaz, const std::string& nfe, bool reenviar)
{
    const ClassSefaz::Resposta resposta = sefaz.Consultar(dados.chave, dados.id);
    if (Um(resposta.cstat, { 100, 150 })) {
        const std::string protocolo = ClassSefaz::Elemento(resposta.xml, "protNFe");
        const wxString resumo = ClassSefaz::Tag(protocolo, "digVal");
        if (!resumo.empty() && resumo != ClassSefaz::Tag(nfe, "DigestValue")) {
            ClassSefaz::Resposta outra = resposta;
            outra.xmotivo = L"A Sefaz já tem uma nota autorizada com este número, e o conteúdo dela é outro.";
            return Rejeitada(dados, outra, true);
        }
        return Autorizada(dados, nfe, protocolo);
    }
    if (Um(resposta.cstat, { 101, 151, 155 })) {
        Mudar(dados, "C", resposta);
        return { false, L"Esta nota está cancelada na Sefaz.\n\n" + resposta.Texto() };
    }
    if (Um(resposta.cstat, { 110, 205, 301, 302, 303 })) {
        return Rejeitada(dados, resposta, true);
    }
    if (resposta.cstat == 217 && reenviar) { // nao consta: o envio anterior nao chegou
        return Enviar(dados, sefaz, nfe);
    }
    Mudar(dados, "E", resposta);
    return { false, (resposta.cstat == 217 ? wxString(L"A nota ainda não consta na Sefaz. Clique em Emitir: o ERP consulta mais uma vez e, se for o caso, envia de novo.") :
        wxString(L"Ainda não dá para saber se a Sefaz autorizou a nota. Ela fica como Enviada, sem poder ser mudada. "
            L"Clique em Emitir daqui a pouco: o ERP consulta a Sefaz antes de enviar de novo.")) + "\n\n" + resposta.Texto() };
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Autorizada(const Dados& dados, const std::string& nfe, const std::string& protocolo)
{
    ClassSefaz::Resposta resposta;
    long codigo = 0;
    ClassSefaz::Tag(protocolo, "cStat").ToLong(&codigo);
    resposta.cstat = static_cast<int>(codigo);
    resposta.xmotivo = ClassSefaz::Tag(protocolo, "xMotivo");
    const wxString numero = ClassSefaz::Tag(protocolo, "nProt");
    wxString quando = ClassSefaz::Tag(protocolo, "dhRecbto").Left(19);
    quando.Replace("T", " ");
    if (protocolo.empty() || numero.empty() || ClassSefaz::Tag(protocolo, "chNFe") != dados.chave) {
        throw ERPException(L"A Sefaz respondeu que a nota está autorizada, mas o protocolo não é o dela. Clique em Emitir para consultar de novo.");
    }
    Transacao transacao(database);
    Mudar(dados, "A", resposta, ", protocolo = " + database.Escapar(numero) + ", ts_autorizacao = " + database.Escapar(quando));
    GravarXML(database, dados.id, wxString(), std::string("<?xml version=\"1.0\" encoding=\"UTF-8\"?><nfeProc xmlns=\"") + NAMESPACE + "\" versao=\"4.00\">" + nfe +
        protocolo + "</nfeProc>");
    transacao.Confirmar();
    return { true, dados.Nome() + wxString::Format(L" autorizada em homologação, sem valor fiscal.\n\nProtocolo %s.", numero) };
}

ClassEmissorNFe::Resultado ClassEmissorNFe::Rejeitada(const Dados& dados, const ClassSefaz::Resposta& resposta, bool sem_numero)
{
    Mudar(dados, "J", resposta, sem_numero ? ", numero = NULL, chave = NULL" : "");
    return { false, L"A Sefaz rejeitou a nota:\n\n" + resposta.Texto() + "\n\n" + (sem_numero ?
        L"O número dela não pode mais ser usado, e ela vai receber outro quando você emitir de novo." :
        L"Clique em Editar, acerte e emita de novo. O número continua o mesmo.") };
}

void ClassEmissorNFe::Mudar(const Dados& dados, const wxString& situacao, const ClassSefaz::Resposta& resposta, const wxString& mais)
{
    const wxString motivo = resposta.erro.empty() ? resposta.xmotivo : resposta.erro;
    database.Execute("UPDATE nota_fiscal SET situacao = '" + situacao + "', cstat = " + (resposta.cstat ? wxString::Format("%d", resposta.cstat) :
        wxString("NULL")) + ", motivo = " + (motivo.empty() ? wxString("NULL") : database.Escapar(motivo.Left(255))) + mais + ", " + Edicao(database) +
        " WHERE id = " + dados.id);
}

// ---- XML

void ClassEmissorNFe::GravarXML(ClassDatabase& database, const wxString& nota, const wxString& evento, const std::string& xml)
{
    const wxString conteudo = "X'" + ParaHexadecimal(xml) + "'";
    const DataSet atual = database.Execute("SELECT id FROM nota_fiscal_xml WHERE u_delete IS NULL AND id_evento " +
        (evento.empty() ? wxString("IS NULL") : "= " + evento) + " AND id_nota_fiscal = " + nota + " ORDER BY id DESC LIMIT 1");
    if (!atual.linhas.empty()) {
        database.Execute("UPDATE nota_fiscal_xml SET xml = " + conteudo + ", " + Edicao(database) + " WHERE id = " + atual.linhas[0][0]);
        return;
    }
    database.Execute("INSERT INTO nota_fiscal_xml(id_nota_fiscal, id_evento, xml, u_insert, ts_insert) VALUES(" + nota + ", " +
        (evento.empty() ? wxString("NULL") : evento) + ", " + conteudo + ", " +
        (database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL")) + ", " + database.SqlAgora() + ")");
}

ClassEmissorNFe::Arquivo ClassEmissorNFe::LerXML(ClassDatabase& database, const wxString& nota)
{
    const DataSet dados = database.Execute("SELECT HEX(x.xml), n.chave, n.situacao FROM nota_fiscal_xml x JOIN nota_fiscal n ON n.id = x.id_nota_fiscal "
        "WHERE x.u_delete IS NULL AND x.id_evento IS NULL AND x.id_nota_fiscal = " + database.Escapar(nota) + " ORDER BY x.id DESC LIMIT 1");
    if (dados.linhas.empty() || dados.linhas[0][0].empty()) {
        throw ERPException(L"Esta nota ainda não tem o XML. Ele é feito ao emitir.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    return { (linha[1].empty() ? "nota-" + nota : linha[1]) + (linha[2] == "A" || linha[2] == "C" ? "-procNFe.xml" : "-NFe.xml"),
        DeHexadecimal(linha[0]) };
}
