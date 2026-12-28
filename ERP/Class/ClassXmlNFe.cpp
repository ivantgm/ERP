#include "ClassXmlNFe.h"
#include "ClassException.h"
#include "ClassSchemaNFe.h"
#include "Util.h"
#include <libxml/parser.h>
#include <libxml/xmlschemas.h>
#include <wx/filename.h>
#include <wx/regex.h>
#include <wx/tokenzr.h>
#include <algorithm>
#include <memory>
#include <set>

using Json = ClassXmlNFe::Json;

static const char* const NAMESPACE = "http://www.portalfiscal.inf.br/nfe";

static wxString ArquivoSchema(const wxString& nome = "nfe_v4.00.xsd")
{
    return PastaPrograma() + wxFILE_SEP_PATH + "esquemas" + wxFILE_SEP_PATH + nome;
}

static std::vector<std::string> Partes(const std::string& caminho)
{
    std::vector<std::string> partes;
    for (size_t inicio = 0; inicio <= caminho.length();) {
        const size_t fim = std::min(caminho.find('/', inicio), caminho.length());
        partes.push_back(caminho.substr(inicio, fim - inicio));
        inicio = fim + 1;
    }
    return partes;
}

// ---- Catalogo

struct ClassXmlNFe::Catalogo
{
    Json dados;
    Campo raiz;

    Catalogo(void) : dados(ClassSchemaNFe::Abrir(ArquivoSchema()))
    {
        std::map<std::string, Campo*> grupos = { { "", &raiz } }; // o ultimo com cada caminho
        for (const Json& no : dados.at("campos")) {
            const std::string caminho = no.at("caminho");
            const size_t barra = caminho.rfind('/');
            Campo& pai = *grupos.at(barra == std::string::npos ? std::string() : caminho.substr(0, barra));
            pai.filhos.push_back({ caminho.substr(barra == std::string::npos ? 0 : barra + 1), caminho, &no, {} });
            grupos[caminho] = &pai.filhos.back();
        }
    }
};

const ClassXmlNFe::Catalogo& ClassXmlNFe::LerCatalogo(void)
{
    static const Catalogo catalogo; // se lancar, a proxima vez tenta de novo
    return catalogo;
}

const ClassXmlNFe::Campo* ClassXmlNFe::Campo::Filho(const std::string& nome) const
{
    const auto filho = std::find_if(filhos.begin(), filhos.end(), [&](const Campo& campo) { return campo.nome == nome; });
    return filho != filhos.end() ? &*filho : nullptr;
}

ClassXmlNFe::No* ClassXmlNFe::No::Filho(const Campo* campo)
{
    const auto filho = std::find_if(filhos.rbegin(), filhos.rend(), [&](const No& no) { return no.campo == campo; });
    return filho != filhos.rend() ? &*filho : nullptr;
}

ClassXmlNFe::ClassXmlNFe(void)
{
    raiz.campo = &LerCatalogo().raiz;
}

bool ClassXmlNFe::Existe(const std::string& caminho)
{
    const Campo* campo = &LerCatalogo().raiz;
    for (const std::string& parte : Partes(caminho)) {
        campo = campo ? campo->Filho(parte) : nullptr;
    }
    return campo != nullptr;
}

// O mesmo CST pode abrir tambem um grupo de partilha ou de repasse (ICMSPart e ICMSST), que vem depois no schema.
std::string ClassXmlNFe::Situacao(const std::string& imposto, const std::string& campo, const wxString& valor)
{
    for (const Json& situacao : LerCatalogo().dados.at("situacoes")) {
        if (situacao.at("imposto") == imposto && situacao.at("campo") == campo && situacao.at("valor") == valor.utf8_string()) {
            const std::string grupo = situacao.at("grupo");
            return grupo.substr(grupo.rfind('/') + 1);
        }
    }
    return std::string();
}

// ---- Preenchimento

ClassXmlNFe::No& ClassXmlNFe::Grupo::Abrir(const std::string& caminho, bool novo) const
{
    No* atual = no;
    const std::vector<std::string> partes = Partes(caminho);
    for (size_t i = 0; i < partes.size(); i++) {
        const Campo* campo = atual->campo->Filho(partes[i]);
        if (!campo) {
            throw ERPException(wxString::Format(L"O schema da NF-e não tem o campo \"%s\" em \"%s\".", caminho, atual->campo->caminho));
        }
        No* filho = novo && i + 1 == partes.size() ? nullptr : atual->Filho(campo);
        if (!filho) {
            atual->filhos.push_back({ campo, {}, {} });
            filho = &atual->filhos.back();
        }
        atual = filho;
    }
    return *atual;
}

void ClassXmlNFe::Grupo::Por(const std::string& caminho, const Json& valor) const
{
    if (TextoDoJson(valor).Strip(wxString::both).empty()) {
        return;
    }
    No& campo = Abrir(caminho, false);
    campo.texto = Escrever(*campo.campo, valor);
}

ClassXmlNFe::Grupo ClassXmlNFe::Grupo::Novo(const std::string& caminho) const
{
    return Grupo(Abrir(caminho, true));
}

std::string ClassXmlNFe::Escrever(const Campo& campo, const Json& valor)
{
    if (valor.is_boolean()) {
        return valor.get<bool>() ? "1" : "0";
    }
    if (campo.EhDecimal()) {
        return Decimal::DoJson(valor).Arredondar(campo.no->at("casas")).Texto(campo.no->at("casas_minimas")).utf8_string();
    }
    return Limpar(TextoDoJson(valor)).utf8_string();
}

wxString ClassXmlNFe::Limpar(const wxString& texto)
{
    static const std::map<wxUint32, const char*> PARECIDAS = { { 0x2013, "-" }, { 0x2014, "-" }, { 0x2212, "-" }, { 0x2018, "'" },
        { 0x2019, "'" }, { 0x201C, "\"" }, { 0x201D, "\"" }, { 0x2022, "-" }, { 0x2026, "..." }, { 0x20AC, "EUR" }, { 0x2122, "TM" },
        { 0x00A0, " " } };
    wxString limpo;
    for (const wxUniChar letra : texto) {
        const wxUint32 codigo = letra.GetValue();
        const auto parecida = PARECIDAS.find(codigo);
        const wxString parte = parecida != PARECIDAS.end() ? wxString(parecida->second) : codigo <= ' ' ? wxString(" ") :
            codigo < 0x7F || (codigo > 0xA0 && codigo <= 0xFF) ? wxString(letra) : wxString();
        limpo += parte == " " && (limpo.empty() || limpo.Last() == ' ') ? wxString() : parte;
    }
    return limpo.Strip(wxString::trailing);
}

// ---- Consulta

std::vector<const ClassXmlNFe::No*> ClassXmlNFe::Achar(const No& no, const std::string& caminho)
{
    std::vector<const No*> achados = { &no };
    for (const std::string& parte : Partes(caminho)) {
        std::vector<const No*> dentro;
        for (const No* pai : achados) {
            for (const No& filho : pai->filhos) {
                if (parte == "*" || filho.campo->nome == parte) {
                    dentro.push_back(&filho);
                }
            }
        }
        achados = std::move(dentro);
    }
    return achados;
}

Decimal ClassXmlNFe::SomarEm(const No& no, const std::string& caminho)
{
    Decimal soma;
    for (const No* achado : Achar(no, caminho)) {
        soma += Decimal::DoJson(achado->texto);
    }
    return soma;
}

// ---- Conferencia

static bool Confere(const Json& campo, const wxString& texto)
{
    static std::map<std::string, std::unique_ptr<wxRegEx>> lidas; // so a thread da tela monta notas
    if (!campo.contains("padrao")) {
        return true;
    }
    for (const Json& padrao : campo.at("padrao")) {
        std::unique_ptr<wxRegEx>& expressao = lidas[padrao.get<std::string>()];
        if (!expressao) {
            expressao = std::make_unique<wxRegEx>("^(?:" + wxString::FromUTF8(padrao.get<std::string>()) + ")$", wxRE_ADVANCED | wxRE_NOSUB);
        }
        if (expressao->IsValid() && !expressao->Matches(texto)) { // a que nao for valida, quem confere e o XSD
            return false;
        }
    }
    return true;
}

wxString ClassXmlNFe::Nome(const Campo& campo) const
{
    std::string caminho = campo.caminho;
    auto nome = nomes.find(caminho);
    for (size_t inicio = 0, fim; nome == nomes.end() && (inicio = caminho.find('/', inicio)) != std::string::npos; inicio = fim) {
        fim = caminho.find('/', inicio + 1);
        if (fim == std::string::npos) {
            break;
        }
        nome = nomes.find(caminho.substr(0, inicio + 1) + "*" + caminho.substr(fim)); // det/imposto/ICMS/*/CST
    }
    return nome != nomes.end() ? wxString::Format("\"%s\" (%s)", nome->second, campo.nome) : wxString::Format("\"%s\"", caminho);
}

static bool Zero(const std::string& texto)
{
    return texto.find_first_not_of("0.") == std::string::npos;
}

static bool TemCondicao(const Json& campo, const Json& condicao, bool mesma_opcao)
{
    if (!campo.contains("condicoes")) {
        return false;
    }
    const Json& condicoes = campo.at("condicoes");
    return std::any_of(condicoes.begin(), condicoes.end(), [&](const Json& outra) {
        return outra.at("tipo") == condicao.at("tipo") && outra.at("id") == condicao.at("id") &&
            (!mesma_opcao || outra.value("opcao", "") == condicao.value("opcao", ""));
    });
}

// O calculo grava zero no que nao deu nada, e a nota quer esses campos ausentes: sozinho, se for opcional, ou o
// conjunto inteiro, se nenhum valor dele tiver nada. Nos impostos, o zero opcional fica, porque diz algo, como o
// ICMS todo diferido.
void ClassXmlNFe::TirarZerados(No& no) const
{
    const bool imposto = no.campo->caminho.rfind("det/imposto/", 0) == 0;
    no.filhos.remove_if([&](const No& filho) {
        return filho.campo->EhDecimal() && !filho.campo->Requerido() && Zero(filho.texto) &&
            (!imposto || !Confere(*filho.campo->no, wxString::FromUTF8(filho.texto)));
    });
    std::vector<Json> conjuntos;
    for (const Campo& campo : no.campo->filhos) {
        for (const Json& condicao : campo.EhDecimal() ? campo.no->value("condicoes", Json::array()) : Json::array()) {
            if (condicao.at("tipo") == "conjunto" && std::find(conjuntos.begin(), conjuntos.end(), condicao) == conjuntos.end()) {
                conjuntos.push_back(condicao);
            }
        }
    }
    for (const Json& conjunto : conjuntos) {
        const auto do_conjunto = [&](const No& filho) { return TemCondicao(*filho.campo->no, conjunto, false); };
        const bool vale = std::any_of(no.filhos.begin(), no.filhos.end(), [&](const No& filho) {
            const char inicio = filho.campo->nome[0]; // percentual sozinho nao diz nada
            return do_conjunto(filho) && filho.campo->EhDecimal() && (inicio == 'v' || inicio == 'q') && !Zero(filho.texto);
        });
        if (!vale) {
            no.filhos.remove_if(do_conjunto);
        }
    }
}

void ClassXmlNFe::ConferirRequeridos(No& no, const wxString& onde) const
{
    const auto presente = [&](const Json& condicao) {
        return std::any_of(no.filhos.begin(), no.filhos.end(), [&](const No& filho) { return TemCondicao(*filho.campo->no, condicao, true); });
    };
    std::set<std::string> vistos; // o IPI esta duas vezes no schema
    for (const Campo& campo : no.campo->filhos) {
        if (!vistos.insert(campo.nome).second || !campo.Requerido() || no.Filho(&campo)) {
            continue;
        }
        const Json condicoes = campo.no->value("condicoes", Json::array());
        bool falta = true;
        for (const Json& condicao : condicoes) {
            const bool escolha = condicao.at("tipo") == "escolha";
            // Em uma escolha obrigatoria sem nenhuma opcao, falta a primeira delas.
            const bool nenhuma = escolha && condicao.value("obrigatoria", false) && condicao.at("id") == condicao.at("opcao") &&
                std::none_of(no.filhos.begin(), no.filhos.end(), [&](const No& filho) { return TemCondicao(*filho.campo->no, condicao, false); });
            falta = falta && (nenhuma || presente(condicao));
        }
        if (!falta) {
            continue;
        }
        if (campo.caminho.rfind("total/", 0) == 0 && campo.EhDecimal()) {
            no.filhos.push_back({ &campo, Escrever(campo, 0), {} });
            continue;
        }
        throw ERPException(wxString::Format(L"Falta preencher o campo %s%s.", Nome(campo), onde));
    }
}

void ClassXmlNFe::ConferirValor(const No& no, const wxString& onde) const
{
    const Json& campo = *no.campo->no;
    const wxString texto = wxString::FromUTF8(no.texto);
    const auto falha = [&](const wxString& motivo) {
        return ERPException(wxString::Format(L"O campo %s%s está com \"%s\", e a NF-e não aceita: %s.", Nome(*no.campo), onde, texto, motivo));
    };
    const int tamanho = static_cast<int>(texto.length());
    if (campo.at("tipo") == "texto" && tamanho < campo.value("minimo", 0)) {
        throw falha(campo.value("minimo", 0) == campo.value("tamanho", 0) ? wxString::Format(L"precisa ter %d caracteres", campo.value("minimo", 0)) :
            wxString::Format(L"precisa ter ao menos %d caracteres", campo.value("minimo", 0)));
    }
    if (campo.contains("tamanho") && tamanho > campo.at("tamanho")) {
        throw falha(wxString::Format(L"só cabem %d caracteres", campo.at("tamanho").get<int>()));
    }
    if (campo.contains("opcoes")) {
        const Json& opcoes = campo.at("opcoes");
        if (std::none_of(opcoes.begin(), opcoes.end(), [&](const Json& opcao) { return opcao.at("valor") == no.texto; })) {
            throw falha(L"não é um dos valores previstos");
        }
    }
    if (campo.at("tipo") == "decimal" && no.texto[0] == '-') {
        throw falha(L"não pode ser negativo");
    }
    if (!Confere(campo, texto)) {
        throw falha(campo.value("so_numeros", false) ? L"só pode ter números" : L"o formato não é o dela");
    }
}

void ClassXmlNFe::Acertar(No& no, const wxString& onde) const
{
    for (No& filho : no.filhos) {
        if (filho.campo->EhGrupo()) {
            const No* numero = filho.campo->caminho == "det" ? filho.Filho(filho.campo->Filho("@nItem")) : nullptr;
            Acertar(filho, numero ? wxString::Format(L", no item %s", numero->texto) : onde);
        }
    }
    no.filhos.remove_if([](const No& filho) { return filho.campo->EhGrupo() && filho.filhos.empty() && !filho.campo->Requerido(); });
    TirarZerados(no);
    if (no.filhos.empty() && !no.campo->Requerido()) {
        return; // sai no grupo de cima
    }
    ConferirRequeridos(no, onde);
    for (const No& filho : no.filhos) {
        if (!filho.campo->EhGrupo()) {
            ConferirValor(filho, onde);
        }
    }
}

// ---- Texto

std::string ClassXmlNFe::Escapar(const std::string& texto)
{
    std::string escapado;
    for (const char letra : texto) {
        switch (letra) {
        case '&': escapado += "&amp;"; break;
        case '<': escapado += "&lt;"; break;
        case '>': escapado += "&gt;"; break;
        case '\r': escapado += "&#xD;"; break;
        default: escapado += letra;
        }
    }
    return escapado;
}

void ClassXmlNFe::Serializar(const No& no, std::string& texto, const std::string& atributos)
{
    const std::string& nome = no.campo->nome.empty() ? std::string("infNFe") : no.campo->nome;
    texto += "<" + nome + atributos;
    // Os atributos saem na ordem alfabetica, que e a da forma canonica. Os valores deles nao tem o que escapar.
    std::map<std::string, std::string> dela;
    for (const No& filho : no.filhos) {
        if (filho.campo->nome[0] == '@') {
            dela[filho.campo->nome.substr(1)] = filho.texto;
        }
    }
    for (const auto& atributo : dela) {
        texto += " " + atributo.first + "=\"" + atributo.second + "\"";
    }
    texto += ">" + Escapar(no.texto);
    for (const Campo& campo : no.campo->filhos) {
        for (const No& filho : no.filhos) {
            if (filho.campo == &campo && campo.nome[0] != '@') {
                Serializar(filho, texto);
            }
        }
    }
    texto += "</" + nome + ">";
}

std::string ClassXmlNFe::InfNFe(void)
{
    Acertar(raiz, wxString());
    std::string texto;
    Serializar(raiz, texto, std::string(" xmlns=\"") + NAMESPACE + "\"");
    return texto;
}

// ---- XSD oficial

using Esquema = std::unique_ptr<xmlSchema, decltype(&xmlSchemaFree)>;

static void AoErrar(void* mensagens, const xmlError* erro)
{
    wxString& texto = *static_cast<wxString*>(mensagens);
    if (erro && erro->message && texto.length() < 1000) {
        texto += wxString::FromUTF8(erro->message);
    }
}

#if LIBXML_VERSION < 21200 // o erro ainda nao era const
#define FUNCAO_ERRO(funcao) reinterpret_cast<xmlStructuredErrorFunc>(funcao)
#else
#define FUNCAO_ERRO(funcao) funcao
#endif

static xmlSchema& LerEsquema(const wxString& nome)
{
    static std::map<wxString, Esquema> lidos;
    const auto lido = lidos.find(nome);
    if (lido != lidos.end()) {
        return *lido->second;
    }
    wxString erros;
    const wxString arquivo = ArquivoSchema(nome);
    const std::unique_ptr<xmlSchemaParserCtxt, decltype(&xmlSchemaFreeParserCtxt)> leitor(xmlSchemaNewParserCtxt(arquivo.utf8_str()),
        &xmlSchemaFreeParserCtxt);
    if (leitor) {
        xmlSchemaSetParserStructuredErrors(leitor.get(), FUNCAO_ERRO(AoErrar), &erros);
    }
    Esquema esquema(leitor ? xmlSchemaParse(leitor.get()) : nullptr, &xmlSchemaFree);
    if (!esquema) {
        throw ERPException(wxString::Format(L"Não foi possível ler os schemas da NF-e em \"%s\".\n\n%s", arquivo, erros));
    }
    return *lidos.emplace(nome, std::move(esquema)).first->second;
}

void ClassXmlNFe::ConferirNoEsquema(const std::string& texto, const wxString& nome)
{
    wxString erros;
    xmlSchema& esquema = LerEsquema(nome);
    const std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)> documento(
        xmlReadMemory(texto.data(), static_cast<int>(texto.size()), "nfe.xml", "UTF-8", XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING),
        &xmlFreeDoc);
    const std::unique_ptr<xmlSchemaValidCtxt, decltype(&xmlSchemaFreeValidCtxt)> conferencia(xmlSchemaNewValidCtxt(&esquema),
        &xmlSchemaFreeValidCtxt);
    if (!documento || !conferencia) {
        throw ERPException(L"Não foi possível conferir o XML com o schema da Sefaz.");
    }
    xmlSchemaSetValidStructuredErrors(conferencia.get(), FUNCAO_ERRO(AoErrar), &erros);
    if (xmlSchemaValidateDoc(conferencia.get(), documento.get()) != 0) {
        erros.Replace(wxString("{") + NAMESPACE + "}", "");
        throw ERPException(L"O XML não passou na conferência com o schema da Sefaz, e não foi enviado.\n\n" + erros.Strip(wxString::both));
    }
}
