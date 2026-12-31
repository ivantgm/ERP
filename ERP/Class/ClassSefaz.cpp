#include "ClassSefaz.h"
#include "IniciarCurl.h"
#include "Util.h"
#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/xml/xml.h>
#include <algorithm>
#include <iterator>

static const char* const NAMESPACE = "http://www.portalfiscal.inf.br/nfe";
static const long SEGUNDOS_CONECTAR = 20, SEGUNDOS_RESPOSTA = 90;
static const size_t MAXIMO_RESPOSTA = 20 * 1024 * 1024;

// Nome no wsdl e a operacao, na ordem de Servico.
static const struct { const char* nome; const char* operacao; } SERVICOS[] = {
    { "NFeStatusServico4", "nfeStatusServicoNF" }, { "NFeAutorizacao4", "nfeAutorizacaoLote" }, { "NFeConsultaProtocolo4", "nfeConsultaNF" },
    { "NFeRecepcaoEvento4", "nfeRecepcaoEvento" }, { "NFeInutilizacao4", "nfeInutilizacaoNF" },
    { "NFeDistribuicaoDFe", "nfeDistDFeInteresse" } };

// Enderecos de homologacao da NF-e e da NFC-e, conferidos em 28/12/2026 com as paginas das Secretarias de SP, PE e GO e com a
// lista do projeto sped-nfe. Os da inutilizacao, em 31/12/2026, so com a lista. Os caminhos seguem a ordem de Servico.
struct Autorizador
{
    const char* ufs;
    const char* endereco;
    const char* caminhos[5];
};
static const char* const CAMINHOS_SVRS[] = { "/ws/NfeStatusServico/NfeStatusServico4.asmx", "/ws/NfeAutorizacao/NFeAutorizacao4.asmx",
    "/ws/NfeConsulta/NfeConsulta4.asmx", "/ws/recepcaoevento/recepcaoevento4.asmx", "/ws/nfeinutilizacao/nfeinutilizacao4.asmx" };
static const Autorizador DA_NFE[] = {
    { "AM", "https://homnfe.sefaz.am.gov.br/services2/services", { "/NfeStatusServico4", "/NfeAutorizacao4", "/NfeConsulta4",
        "/RecepcaoEvento4", "/NfeInutilizacao4" } },
    { "BA", "https://hnfe.sefaz.ba.gov.br/webservices", { "/NFeStatusServico4/NFeStatusServico4.asmx",
        "/NFeAutorizacao4/NFeAutorizacao4.asmx", "/NFeConsultaProtocolo4/NFeConsultaProtocolo4.asmx",
        "/NFeRecepcaoEvento4/NFeRecepcaoEvento4.asmx", "/NFeInutilizacao4/NFeInutilizacao4.asmx" } },
    { "GO", "https://homolog.sefaz.go.gov.br/nfe/services", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "MG", "https://hnfe.fazenda.mg.gov.br/nfe2/services", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "MS", "https://hom.nfe.sefaz.ms.gov.br/ws", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "MT", "https://homologacao.sefaz.mt.gov.br/nfews/v2/services", { "/NfeStatusServico4", "/NfeAutorizacao4", "/NfeConsulta4",
        "/RecepcaoEvento4", "/NfeInutilizacao4" } },
    { "PE", "https://nfehomolog.sefaz.pe.gov.br/nfe-service/services", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "PR", "https://homologacao.nfe.sefa.pr.gov.br/nfe", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "RS", "https://nfe-homologacao.sefazrs.rs.gov.br", { CAMINHOS_SVRS[0], CAMINHOS_SVRS[1], CAMINHOS_SVRS[2], CAMINHOS_SVRS[3], CAMINHOS_SVRS[4] } },
    { "SP", "https://homologacao.nfe.fazenda.sp.gov.br/ws", { "/nfestatusservico4.asmx", "/nfeautorizacao4.asmx",
        "/nfeconsultaprotocolo4.asmx", "/nferecepcaoevento4.asmx", "/nfeinutilizacao4.asmx" } },
    { "MA", "https://hom.sefazvirtual.fazenda.gov.br", { "/NFeStatusServico4/NFeStatusServico4.asmx",
        "/NFeAutorizacao4/NFeAutorizacao4.asmx", "/NFeConsultaProtocolo4/NFeConsultaProtocolo4.asmx",
        "/NFeRecepcaoEvento4/NFeRecepcaoEvento4.asmx", "/NFeInutilizacao4/NFeInutilizacao4.asmx" } },
    { "AC AL AP CE DF ES PA PB PI RJ RN RO RR SC SE TO", "https://nfe-homologacao.svrs.rs.gov.br",
        { CAMINHOS_SVRS[0], CAMINHOS_SVRS[1], CAMINHOS_SVRS[2], CAMINHOS_SVRS[3], CAMINHOS_SVRS[4] } },
};

static const Autorizador DA_NFCE[] = {
    { "AM", "https://homnfce.sefaz.am.gov.br/nfce-services/services", { "/NfeStatusServico4", "/NfeAutorizacao4", "/NfeConsulta4",
        "/RecepcaoEvento4", "/NfeInutilizacao4" } },
    { "GO", "https://homolog.sefaz.go.gov.br/nfe/services", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "MG", "https://hnfce.fazenda.mg.gov.br/nfce/services", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "MS", "https://hom.nfce.sefaz.ms.gov.br/ws", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "MT", "https://homologacao.sefaz.mt.gov.br/nfcews/services", { "/NfeStatusServico4", "/NfeAutorizacao4", "/NfeConsulta4",
        "/RecepcaoEvento4", "/NfeInutilizacao4" } },
    { "PR", "https://homologacao.nfce.sefa.pr.gov.br/nfce", { "/NFeStatusServico4", "/NFeAutorizacao4", "/NFeConsultaProtocolo4",
        "/NFeRecepcaoEvento4", "/NFeInutilizacao4" } },
    { "RS", "https://nfce-homologacao.sefazrs.rs.gov.br", { CAMINHOS_SVRS[0], CAMINHOS_SVRS[1], CAMINHOS_SVRS[2], CAMINHOS_SVRS[3], CAMINHOS_SVRS[4] } },
    { "SP", "https://homologacao.nfce.fazenda.sp.gov.br/ws", { "/NFeStatusServico4.asmx", "/NFeAutorizacao4.asmx",
        "/NFeConsultaProtocolo4.asmx", "/NFeRecepcaoEvento4.asmx", "/NFeInutilizacao4.asmx" } },
    { "AC AL AP BA CE DF ES MA PA PB PE PI RJ RN RO RR SC SE TO", "https://nfce-homologacao.svrs.rs.gov.br",
        { CAMINHOS_SVRS[0], CAMINHOS_SVRS[1], CAMINHOS_SVRS[2], CAMINHOS_SVRS[3], CAMINHOS_SVRS[4] } },
};

// A SVC, so da NF-e. Os servidores sao os mesmos da Sefaz Virtual de cada uma, e o caminho da SVC-AN e o nome do servico, duas
// vezes. Conferido em 31/12/2026 com a lista do projeto sped-nfe. O CE, o PA e o PI variam conforme a fonte: confira no portal
// da NF-e antes de usar em producao. Os outros estados usam a SVC-AN.
static const char* const DA_SVC_AN = "https://hom.sefazvirtual.fazenda.gov.br";
static const char* const DA_SVC_RS = "https://nfe-homologacao.svrs.rs.gov.br";
static const char* const UFS_SVC_RS = "AM BA GO MA MS MT PE PR";

// O Ambiente Nacional, igual para todos os estados. Conferido em 30/12/2026 com a lista do projeto sped-nfe.
static const char* const DO_NACIONAL = "https://hom1.nfe.fazenda.gov.br";

static const std::pair<const char*, int> CODIGOS_UF[] = { { "RO", 11 }, { "AC", 12 }, { "AM", 13 }, { "RR", 14 }, { "PA", 15 }, { "AP", 16 },
    { "TO", 17 }, { "MA", 21 }, { "PI", 22 }, { "CE", 23 }, { "RN", 24 }, { "PB", 25 }, { "PE", 26 }, { "AL", 27 }, { "SE", 28 }, { "BA", 29 },
    { "MG", 31 }, { "ES", 32 }, { "RJ", 33 }, { "SP", 35 }, { "PR", 41 }, { "SC", 42 }, { "RS", 43 }, { "MS", 50 }, { "MT", 51 }, { "GO", 52 },
    { "DF", 53 } };

ClassSefaz::ClassSefaz(ClassDatabase& database, const wxString& empresa, const wxString& modelo, const Executor& executor)
    : database(database), executor(executor), empresa(empresa), nfce(modelo == "65"), nacional(modelo == NACIONAL)
{
    const DataSet dados = database.Execute("SELECT homologacao, HEX(pfx), senha_pfx, simulador, HEX(simulador_certificado) "
        "FROM empresa WHERE id_pessoa = " + database.Escapar(empresa));
    if (dados.linhas.empty()) {
        throw ERPException(nacional ? L"A empresa não foi encontrada." : L"A empresa da nota não foi encontrada.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    const auto faltando = [](const wxString& texto) { return ERPException(texto + L" Acerte na aba Emissão de notas do cadastro da empresa."); };
    if (linha[0] != "1") {
        throw faltando(nacional ? L"O ERP ainda só recebe notas de teste, em homologação, e a empresa está em produção." :
            L"O ERP ainda só emite notas de teste, em homologação, e a empresa está em produção.");
    }
    if (linha[1].empty()) {
        throw faltando(nacional ? L"A empresa está sem o certificado digital, que a identifica na Sefaz." :
            L"A empresa está sem o certificado digital, que assina a nota.");
    }
    uf = LerUF(database, empresa);
    simulador = linha[3];
    while (simulador.EndsWith("/")) {
        simulador.RemoveLast();
    }
    confiar = DeHexadecimal(linha[4]);
    certificado = std::make_unique<ClassCertificado>(linha[1], linha[2].empty() ? wxString() : Decifrar(linha[2]));
    certificado->ConferirValidade();
}

wxString ClassSefaz::LerUF(ClassDatabase& database, const wxString& empresa)
{
    const DataSet endereco = database.Execute("SELECT m.uf FROM pessoa_endereco e JOIN municipio m ON m.id = e.id_municipio "
        "WHERE e.u_delete IS NULL AND e.id_pessoa = " + database.Escapar(empresa) + " ORDER BY e.padrao DESC, e.id LIMIT 1");
    if (endereco.linhas.empty()) {
        throw ERPException(L"A empresa está sem o município no endereço, e é o estado que diz qual é a Sefaz dela.");
    }
    return endereco.linhas[0][0];
}

int ClassSefaz::FormaSVC(const wxString& uf)
{
    return wxString(UFS_SVC_RS).Contains(uf) ? 7 : 6;
}

void ClassSefaz::Contingencia(bool ligada)
{
    if (ligada && (nfce || nacional)) {
        throw ERPException(L"A SVC só atende a NF-e.");
    }
    contingencia = ligada;
}

int ClassSefaz::CodigoUF(void) const
{
    const auto codigo = std::find_if(std::begin(CODIGOS_UF), std::end(CODIGOS_UF), [&](const auto& par) { return uf == par.first; });
    if (codigo == std::end(CODIGOS_UF)) {
        throw ERPException(wxString::Format(L"O estado \"%s\", do endereço da empresa, não emite NF-e.", uf));
    }
    return codigo->second;
}

wxString ClassSefaz::Endereco(Servico servico) const
{
    const int qual = static_cast<int>(servico);
    if (nacional) {
        const wxString nome = SERVICOS[qual].nome;
        return (simulador.empty() ? wxString(DO_NACIONAL) : simulador + "/an") + "/" + nome + "/" + nome + ".asmx";
    }
    if (contingencia && (servico == Servico::Status || servico == Servico::Autorizacao || servico == Servico::Consulta)) {
        if (FormaSVC(uf) == 7) {
            return (simulador.empty() ? wxString(DA_SVC_RS) : simulador + "/svc-rs") + CAMINHOS_SVRS[qual];
        }
        const wxString nome = SERVICOS[qual].nome;
        return (simulador.empty() ? wxString(DA_SVC_AN) : simulador + "/svc-an") + "/" + nome + "/" + nome + ".asmx";
    }
    if (!simulador.empty()) {
        return simulador + (nfce ? "/nfce" : "") + CAMINHOS_SVRS[qual];
    }
    const Autorizador* const comeco = nfce ? std::begin(DA_NFCE) : std::begin(DA_NFE);
    const Autorizador* const fim = nfce ? std::end(DA_NFCE) : std::end(DA_NFE);
    const Autorizador* const autorizador = std::find_if(comeco, fim, [&](const Autorizador& um) { return wxString(um.ufs).Contains(uf); });
    if (autorizador != fim) {
        return wxString(autorizador->endereco) + autorizador->caminhos[qual];
    }
    throw ERPException(wxString::Format(L"O ERP não tem o endereço da Sefaz do estado \"%s\".", uf));
}

// ---- Servicos

ClassSefaz::Resposta ClassSefaz::Status(void)
{
    return Chamar(Servico::Status, std::string("<consStatServ xmlns=\"") + NAMESPACE + "\" versao=\"4.00\"><tpAmb>" +
        std::to_string(Ambiente()) + "</tpAmb><cUF>" + std::to_string(CodigoUF()) + "</cUF><xServ>STATUS</xServ></consStatServ>", wxString());
}

ClassSefaz::Resposta ClassSefaz::Autorizar(const std::string& nfe, const wxString& nota)
{
    // Uma nota por lote, com a resposta na mesma conexao (indSinc 1).
    return Chamar(Servico::Autorizacao, std::string("<enviNFe xmlns=\"") + NAMESPACE + "\" versao=\"4.00\"><idLote>" +
        nota.utf8_string() + "</idLote><indSinc>1</indSinc>" + nfe + "</enviNFe>", nota);
}

ClassSefaz::Resposta ClassSefaz::Consultar(const wxString& chave, const wxString& nota)
{
    return Chamar(Servico::Consulta, std::string("<consSitNFe xmlns=\"") + NAMESPACE + "\" versao=\"4.00\"><tpAmb>" +
        std::to_string(Ambiente()) + "</tpAmb><xServ>CONSULTAR</xServ><chNFe>" + chave.utf8_string() + "</chNFe></consSitNFe>", nota);
}

ClassSefaz::Resposta ClassSefaz::Evento(const std::string& evento, const wxString& lote, const wxString& nota)
{
    return Chamar(Servico::Evento, Lote(evento, lote.utf8_string()), nota);
}

ClassSefaz::Resposta ClassSefaz::Inutilizar(const std::string& pedido)
{
    return Chamar(Servico::Inutilizacao, pedido, wxString());
}

ClassSefaz::Resposta ClassSefaz::Distribuir(const wxString& documento, const std::string& pedido)
{
    const std::string tag = documento.length() == 11 ? "CPF" : "CNPJ";
    return Chamar(Servico::Distribuicao, std::string("<distDFeInt xmlns=\"") + NAMESPACE + "\" versao=\"1.01\"><tpAmb>" +
        std::to_string(Ambiente()) + "</tpAmb><cUFAutor>" + std::to_string(CodigoUF()) + "</cUFAutor><" + tag + ">" + documento.utf8_string() +
        "</" + tag + ">" + pedido + "</distDFeInt>", wxString());
}

std::string ClassSefaz::Lote(const std::string& evento, const std::string& id)
{
    return std::string("<envEvento xmlns=\"") + NAMESPACE + "\" versao=\"1.00\"><idLote>" + id + "</idLote>" + evento + "</envEvento>";
}

wxString ClassSefaz::Resposta::Texto(void) const
{
    return !erro.empty() ? erro : wxString::Format("%d - %s", cstat, xmotivo);
}

// ---- XML da resposta. O texto original e preservado, porque o protocolo vai junto com a nota como veio.

std::string ClassSefaz::Elemento(const std::string& xml, const std::string& nome)
{
    for (size_t inicio = xml.find('<'); inicio != std::string::npos; inicio = xml.find('<', inicio + 1)) {
        const size_t fim = xml.find_first_of(" \t\r\n/>", inicio + 1);
        if (fim == std::string::npos) {
            break;
        }
        const std::string tag = xml.substr(inicio + 1, fim - inicio - 1); // com o prefixo, se tiver
        const size_t dois_pontos = tag.find(':');
        if (tag.substr(dois_pontos == std::string::npos ? 0 : dois_pontos + 1) != nome) {
            continue;
        }
        const size_t abre = xml.find('>', fim);
        if (abre != std::string::npos && xml[abre - 1] == '/') {
            return xml.substr(inicio, abre + 1 - inicio);
        }
        const size_t fecha = xml.find("</" + tag + ">", fim);
        return fecha == std::string::npos ? std::string() : xml.substr(inicio, fecha + tag.length() + 3 - inicio);
    }
    return std::string();
}

static wxString SemEscapes(const std::string& texto)
{
    wxString limpo = wxString::FromUTF8(texto);
    if (limpo.empty() && !texto.empty()) {
        limpo = wxString(texto.c_str(), wxConvISO8859_1);
    }
    for (const auto& par : { std::make_pair("&lt;", "<"), std::make_pair("&gt;", ">"), std::make_pair("&quot;", "\""),
            std::make_pair("&apos;", "'"), std::make_pair("&amp;", "&") }) {
        limpo.Replace(par.first, par.second);
    }
    return limpo.Strip(wxString::both);
}

wxString ClassSefaz::Tag(const std::string& xml, const std::string& nome)
{
    const std::string elemento = Elemento(xml, nome);
    const size_t inicio = elemento.find('>'), fim = elemento.rfind("</");
    return inicio == std::string::npos || fim == std::string::npos || fim < inicio ? wxString() :
        SemEscapes(elemento.substr(inicio + 1, fim - inicio - 1));
}

static bool EhXml(const std::string& texto)
{
    const wxLogNull sem_log;
    wxMemoryInputStream entrada(texto.data(), texto.size());
    return wxXmlDocument().Load(entrada);
}

// ---- Conexao

// Autoridade Certificadora Raiz Brasileira v10, da ICP-Brasil, que assina o servidor da Sefaz de quase todos os estados e
// que o Windows nem sempre tem. Vale ate 01/07/2032. SHA-256, conferido com o publicado pelo ITI:
// 6E0BFF069A26994C15DE2C4888CC54AF84882E5495B7FBF66BE9CCFFEC7489F6
static const char* const RAIZ_ICP_BRASIL =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIGrDCCBJSgAwIBAgIJANLVi0S/gZNCMA0GCSqGSIb3DQEBDQUAMIGYMQswCQYD\n"
    "VQQGEwJCUjETMBEGA1UECgwKSUNQLUJyYXNpbDE9MDsGA1UECww0SW5zdGl0dXRv\n"
    "IE5hY2lvbmFsIGRlIFRlY25vbG9naWEgZGEgSW5mb3JtYWNhbyAtIElUSTE1MDMG\n"
    "A1UEAwwsQXV0b3JpZGFkZSBDZXJ0aWZpY2Fkb3JhIFJhaXogQnJhc2lsZWlyYSB2\n"
    "MTAwHhcNMTkwNzAxMTkxNTU5WhcNMzIwNzAxMTIwMDU5WjCBmDELMAkGA1UEBhMC\n"
    "QlIxEzARBgNVBAoMCklDUC1CcmFzaWwxPTA7BgNVBAsMNEluc3RpdHV0byBOYWNp\n"
    "b25hbCBkZSBUZWNub2xvZ2lhIGRhIEluZm9ybWFjYW8gLSBJVEkxNTAzBgNVBAMM\n"
    "LEF1dG9yaWRhZGUgQ2VydGlmaWNhZG9yYSBSYWl6IEJyYXNpbGVpcmEgdjEwMIIC\n"
    "IjANBgkqhkiG9w0BAQEFAAOCAg8AMIICCgKCAgEAk3AxKl1ZtP0pNyjChqO7qNkn\n"
    "+/sClZeqiV/Kd7KnnbkDbI2y3VWcUG7feCE/deIxot6GH6JXncRG794UZl+4doD0\n"
    "D0/cEwBd4DvrDSZm0RT40xhmYYOTxZDJxv+coTHdmsT5aNmSkktfjzYX4HQHh/7M\n"
    "em+kTOpT/3E4K6B7KVs9HkOT7nXx5yU1qYbVWqI0qpJM9mOTSFx8C9HiKcHvLCvt\n"
    "1ioXKPAmFuHPkayOcXP2MXeb+VRNjWKU4E+L2t5uZPKVx1M/9i1DztlLb4K8OfYg\n"
    "GaPDUSF1sxnoGk5qZHLleO6KjCpmuQepmgsBvxi2YNO7X2YUwQQx1AXNSolgtkAR\n"
    "5gt+1WzxhbFUhItQqlhqxgWHefLmiT5T/Ctz/P2v+zSO4efkkIzsi1iwD+ypZvM2\n"
    "lnIvB24RcSN6jzmCahLPX4CwjwIK6JsSoMVxIhpZHCguUP4LXqP8IWUZ6WgS/4zB\n"
    "7B9E0EICl2rM1PRy+6ulv+ZOW256e8a0pijUB+hXM1msUq9L92476FAAX8va3sP7\n"
    "+Uut94+bGHmubcTLImWUPrxNT7QyrvE3FyHicfiHioeFL2oV4cXTLZrEq2wS8R4P\n"
    "KPdSzNn5Z9e2uMEGYQaSNO+OwvVycpIhOBOqrm12wJ9ZhWKtM5UOo34/o37r5ZBI\n"
    "TYXAGbhqQDB9mWXwH+0CAwEAAaOB9jCB8zBOBgNVHSAERzBFMEMGBWBMAQEAMDow\n"
    "OAYIKwYBBQUHAgEWLGh0dHA6Ly9hY3JhaXouaWNwYnJhc2lsLmdvdi5ici9EUENh\n"
    "Y3JhaXoucGRmMEAGA1UdHwQ5MDcwNaAzoDGGL2h0dHA6Ly9hY3JhaXouaWNwYnJh\n"
    "c2lsLmdvdi5ici9MQ1JhY3JhaXp2MTAuY3JsMB8GA1UdIwQYMBaAFHTzfv/8n1N6\n"
    "8Xzrqz6kptoYukVjMB0GA1UdDgQWBBR0837//J9TevF866s+pKbaGLpFYzAPBgNV\n"
    "HRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBBjANBgkqhkiG9w0BAQ0FAAOCAgEA\n"
    "eCNhBSuy/Ih/T+1VOtAJju85SrtoE3vET1qXASpmjQllDHG/ph7VFNRAkC+gha+B\n"
    "CbjoA5oJ/8wwl+Qdp1KGz6nXXFTLx3osU+kjm0srmBf9nyXHPqvFyvBeB0A7sYb7\n"
    "TmII9GKD20oCxsdkccR/oE/JuTaNnGq0GYZ2aDb5v62uLi21Y6P9UBiTxZqQ4ojW\n"
    "ET6kXNjlK238jpXv17FR8Sg3VusCvX7Q8eJkavvHHZDeWck2fSA+ycAc2JeL2Z0B\n"
    "MSxGWpH32WM9J8+6XqCJUXHiWEV0zCE8wDYiYC+047pTxQI/gB/FcU7jvylh98DJ\n"
    "kQPHd/Tp6Og3ynlDA9n9uBbxYHVRZs9vsZ/7xTFaxRe+zk8dhgKgZ/3RrcMFB570\n"
    "2t8LFbyuUE/kQVY6rZ0QJ9qMWQ7VPLRwRhiMeU3k8WDJb/tBbOXHBqldTbWyQ+mp\n"
    "MEDWhbrzE/IED82wAuO23Tb05cYk2xC7+Izef8fSc3XdJDuPSbcDpWukzyCDtSEH\n"
    "isLiGEtIbYRiPsF3czlQPsnIEVoTTCWxHCH1zYR6zScSv18Qh69qVe2J40K5jZoP\n"
    "GEOhq/oKhVJQAdvAFW5Odp7mF3Tk9nivjjsctJSxY26LFiV5GRV+07SSse4ti0aO\n"
    "jO5PLg5SWjfcOtBG2rz02EIvQAmLcb0kGBtfdj0lW/w=\n"
    "-----END CERTIFICATE-----\n";

struct ClassSefaz::Conexao // tudo o que a outra thread usa
{
    std::string url, acao, pedido, pfx, senha, confiar;
    bool local = false;
    std::string resposta;
    long http = 0;
    int codigo = 0; // CURLcode
    std::string detalhe;
    bool enviou = false;
};

static size_t Receber(char* dados, size_t um, size_t quantos, void* destino)
{
    std::string& resposta = *static_cast<std::string*>(destino);
    if (resposta.size() + um * quantos > MAXIMO_RESPOSTA) {
        return 0; // interrompe
    }
    resposta.append(dados, um * quantos);
    return um * quantos;
}

// Chamada depois de conectar e combinar a criptografia, logo antes de enviar.
static int AoEnviar(void* enviou, char*, char*, int, int)
{
    *static_cast<bool*>(enviou) = true;
    return CURL_PREREQFUNC_OK;
}

void ClassSefaz::Conectar(Conexao& conexao)
{
    const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), &curl_easy_cleanup);
    curl_slist* lista = curl_slist_append(nullptr, ("Content-Type: application/soap+xml; charset=utf-8; action=\"" + conexao.acao + "\"").c_str());
    lista = curl_slist_append(lista, "Expect:"); // o corpo vai direto, sem esperar o servidor pedir
    const std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> cabecalhos(lista, &curl_slist_free_all);
    if (!curl || !cabecalhos) {
        conexao.codigo = CURLE_FAILED_INIT;
        return;
    }
    char detalhe[CURL_ERROR_SIZE] = {};
    const auto bloco = [](const std::string& texto) {
        return curl_blob{ const_cast<char*>(texto.data()), texto.size(), CURL_BLOB_NOCOPY };
    };
    const curl_blob certificado = bloco(conexao.pfx), confiar = bloco(conexao.confiar);
    curl_easy_setopt(curl.get(), CURLOPT_ERRORBUFFER, detalhe);
    curl_easy_setopt(curl.get(), CURLOPT_URL, conexao.url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_PROTOCOLS_STR, "https"); // nunca sem criptografia
    curl_easy_setopt(curl.get(), CURLOPT_SSLVERSION, static_cast<long>(CURL_SSLVERSION_TLSv1_2));
    curl_easy_setopt(curl.get(), CURLOPT_SSLCERT_BLOB, &certificado);
    curl_easy_setopt(curl.get(), CURLOPT_SSLCERTTYPE, "P12");
    curl_easy_setopt(curl.get(), CURLOPT_KEYPASSWD, conexao.senha.c_str());
    if (!conexao.confiar.empty()) {
        curl_easy_setopt(curl.get(), CURLOPT_CAINFO_BLOB, &confiar);
    }
    if (conexao.local) {
        curl_easy_setopt(curl.get(), CURLOPT_NOPROXY, "*");
    }
    curl_easy_setopt(curl.get(), CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA)); // no Windows, tambem as autoridades dele
    curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, cabecalhos.get());
    curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(conexao.pedido.size()));
    curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDS, conexao.pedido.data());
    curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, &Receber);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &conexao.resposta);
    curl_easy_setopt(curl.get(), CURLOPT_PREREQFUNCTION, &AoEnviar);
    curl_easy_setopt(curl.get(), CURLOPT_PREREQDATA, &conexao.enviou);
    curl_easy_setopt(curl.get(), CURLOPT_CONNECTTIMEOUT, SEGUNDOS_CONECTAR);
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, SEGUNDOS_RESPOSTA);
    curl_easy_setopt(curl.get(), CURLOPT_NOSIGNAL, 1L); // roda em outra thread
    conexao.codigo = curl_easy_perform(curl.get());
    conexao.detalhe = detalhe;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &conexao.http);
}

static wxString Falha(int codigo, bool enviou, const std::string& detalhe)
{
    wxString texto;
    switch (codigo) {
    case CURLE_COULDNT_RESOLVE_HOST:
    case CURLE_COULDNT_RESOLVE_PROXY:
        texto = L"Não foi possível encontrar o servidor da Sefaz. Confira se este computador está com internet.";
        break;
    case CURLE_COULDNT_CONNECT:
        texto = L"Não foi possível conectar com a Sefaz.";
        break;
    case CURLE_OPERATION_TIMEDOUT:
        texto = L"A Sefaz demorou demais para responder.";
        break;
    case CURLE_PEER_FAILED_VERIFICATION:
    case CURLE_SSL_CACERT_BADFILE:
    case CURLE_SSL_ISSUER_ERROR:
        texto = L"O certificado do servidor não é reconhecido por este computador, e nada foi enviado.";
        break;
    case CURLE_SSL_CERTPROBLEM:
        texto = L"O certificado digital da empresa não pôde ser usado na conexão.";
        break;
    default:
        texto = enviou ? L"A conexão com a Sefaz caiu antes da resposta." : L"Não foi possível abrir a conexão segura com a Sefaz.";
    }
    return detalhe.empty() ? texto : texto + " (" + wxString(detalhe.c_str(), wxConvWhateverWorks) + ")"; // o do Windows nao vem em UTF-8
}

ClassSefaz::Resposta ClassSefaz::Chamar(Servico servico, const std::string& xml, const wxString& nota)
{
    IniciarCurl();
    const auto& dele = SERVICOS[static_cast<int>(servico)];
    const std::string wsdl = std::string(NAMESPACE) + "/wsdl/" + dele.nome;
    Conexao conexao;
    conexao.url = Endereco(servico).utf8_string();
    conexao.acao = wsdl + "/" + dele.operacao;
    const bool distribuicao = servico == Servico::Distribuicao; // o unico com um elemento a mais em volta
    const std::string xmlns = " xmlns=\"" + wsdl + "\"", operacao = dele.operacao;
    conexao.pedido = "<?xml version=\"1.0\" encoding=\"utf-8\"?><soap:Envelope xmlns:soap=\"http://www.w3.org/2003/05/soap-envelope\"><soap:Body>" +
        (distribuicao ? "<" + operacao + xmlns + "><nfeDadosMsg>" : "<nfeDadosMsg" + xmlns + ">") + xml + "</nfeDadosMsg>" +
        (distribuicao ? "</" + operacao + ">" : std::string()) + "</soap:Body></soap:Envelope>";
    conexao.pfx = certificado->PFX();
    conexao.senha = certificado->Senha();
    conexao.confiar = simulador.empty() ? RAIZ_ICP_BRASIL : confiar;
    conexao.local = !simulador.empty();

    const wxString usuario = database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
    database.Execute("INSERT INTO webservice_log(id_empresa, id_nota_fiscal, servico, ambiente, url, ts_request, xml_request, u_insert, ts_insert) "
        "VALUES(" + database.Escapar(empresa) + ", " + (nota.empty() ? wxString("NULL") : database.Escapar(nota)) + ", " +
        database.Escapar(dele.nome) + ", " + wxString::Format("%d", Ambiente()) + ", " + database.Escapar(wxString::FromUTF8(conexao.url)) + ", " +
        database.SqlAgora() + ", X'" + ParaHexadecimal(conexao.pedido) + "', " + usuario + ", " + database.SqlAgora() + ")");
    const wxString log = wxString::Format("%lld", database.UltimoId());

    const auto trabalho = [&conexao] { Conectar(conexao); };
    if (executor) {
        executor(trabalho);
    }
    else {
        trabalho();
    }

    Resposta resposta;
    resposta.enviou = conexao.enviou;
    resposta.http = conexao.http;
    if (conexao.codigo != CURLE_OK) {
        resposta.erro = Falha(conexao.codigo, conexao.enviou, conexao.detalhe);
    }
    else {
        const std::string mensagem = Elemento(conexao.resposta, distribuicao ? "nfeDistDFeInteresseResult" : "nfeResultMsg");
        const size_t inicio = mensagem.find('>'), fim = mensagem.rfind("</");
        if (EhXml(conexao.resposta) && inicio != std::string::npos && fim != std::string::npos && fim > inicio) {
            resposta.xml = mensagem.substr(inicio + 1, fim - inicio - 1);
            // O que interessa e a nota ou o evento, e nao o lote: ele so conta se eles nem foram processados.
            const std::string dentro = servico == Servico::Autorizacao ? Elemento(resposta.xml, "infProt") :
                servico == Servico::Evento ? Elemento(resposta.xml, "infEvento") : std::string();
            const std::string& onde = dentro.empty() ? resposta.xml : dentro;
            long codigo = 0;
            Tag(onde, "cStat").ToLong(&codigo);
            resposta.cstat = static_cast<int>(codigo);
            resposta.xmotivo = Tag(onde, "xMotivo");
        }
        if (!resposta.cstat) {
            const wxString motivo = Tag(Elemento(conexao.resposta, "Reason"), "Text"); // soap:Fault
            resposta.erro = conexao.http != 200 || !motivo.empty() ? wxString::Format(L"O servidor da Sefaz respondeu com o erro HTTP %ld%s.",
                conexao.http, motivo.empty() ? wxString() : ": " + motivo) : wxString(L"A resposta da Sefaz não pôde ser entendida.");
        }
    }
    database.Execute("UPDATE webservice_log SET ts_response = " + (conexao.resposta.empty() ? wxString("NULL") : database.SqlAgora()) +
        ", xml_response = " + (conexao.resposta.empty() ? wxString("NULL") : "X'" + ParaHexadecimal(conexao.resposta) + "'") +
        ", http_status = " + (conexao.http ? wxString::Format("%ld", conexao.http) : wxString("NULL")) +
        ", cstat = " + (resposta.cstat ? wxString::Format("%d", resposta.cstat) : wxString("NULL")) +
        ", xmotivo = " + (resposta.xmotivo.empty() ? wxString("NULL") : database.Escapar(resposta.xmotivo.Left(255))) +
        ", erro = " + (resposta.erro.empty() ? wxString("NULL") : database.Escapar(resposta.erro)) + " WHERE id = " + log);
    return resposta;
}
