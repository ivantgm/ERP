#include "ClassSchemaNFe.h"
#include "ClassException.h"
#include "Util.h"
#include <wx/dir.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/wfstream.h>
#include <wx/zipstrm.h>
#include <algorithm>
#include <set>
#include <tuple>

using Json = ClassSchemaNFe::Json;

static const wxChar* const SCHEMA_PRINCIPAL = L"nfe_v4.00.xsd";
static const size_t MAXIMO_ARQUIVO = 20 * 1024 * 1024; // o maior tem menos de 1 MB
static const int MAXIMO_NIVEL = 30;                    // a nota tem 7

// ================================================================
// Leitura do XSD
// ================================================================

// Nome sem o prefixo: "xs:element" vira "element".
static std::string SemPrefixo(const wxString& nome)
{
    return nome.AfterLast(':').utf8_string();
}

static std::string Marca(const wxXmlNode* no)
{
    return SemPrefixo(no->GetName());
}

static std::string Ler(const wxXmlNode* no, const char* atributo)
{
    return no->GetAttribute(atributo).utf8_string();
}

static const wxXmlNode* Filho(const wxXmlNode* no, const char* marca)
{
    for (const wxXmlNode* filho = no->GetChildren(); filho; filho = filho->GetNext()) {
        if (filho->GetType() == wxXML_ELEMENT_NODE && Marca(filho) == marca) {
            return filho;
        }
    }
    return nullptr;
}

// Um XSD com um recurso que o conversor nao conhece daria um catalogo incompleto.
[[noreturn]] static void NaoConhecido(const wxXmlNode* no, const std::string& pasta)
{
    throw ERPException(wxString::Format(
        L"O schema usa \"%s\" em \"%s\" (linha %d), e o conversor ainda não sabe ler isso. O catálogo ficaria incompleto.",
        no->GetName(), wxString::FromUTF8(pasta), no->GetLineNumber()));
}

static int Quantidade(const wxXmlNode* no, const char* atributo)
{
    const std::string texto = Ler(no, atributo);
    if (texto.empty()) {
        return 1;
    }
    if (texto == "unbounded") {
        return 0;
    }
    long valor = 0;
    if (!wxString(texto).ToLong(&valor) || valor < 0) {
        throw ERPException(wxString::Format(L"O schema tem uma quantidade inválida: \"%s\" (linha %d).",
            wxString::FromUTF8(texto), no->GetLineNumber()));
    }
    return static_cast<int>(valor);
}

// A documentacao do schema em uma linha, sem espacos repetidos.
static std::string Descricao(const wxXmlNode* no)
{
    const wxXmlNode* anotacao = Filho(no, "annotation");
    if (!anotacao) {
        return std::string();
    }
    wxString texto;
    for (const wxXmlNode* filho = anotacao->GetChildren(); filho; filho = filho->GetNext()) {
        if (filho->GetType() == wxXML_ELEMENT_NODE && Marca(filho) == "documentation") {
            texto += filho->GetNodeContent() + " ";
        }
    }
    wxString limpo;
    for (const wxUniChar letra : texto) {
        const bool espaco = letra == ' ' || letra == '\t' || letra == '\n' || letra == '\r' || letra == 0xA0;
        if (!espaco) {
            limpo += letra;
        }
        else if (!limpo.empty() && limpo.Last() != ' ') {
            limpo += ' ';
        }
    }
    return limpo.Trim().utf8_string();
}

// Primeiro campo dentro de uma escolha ou de um conjunto, que da nome a ele.
static std::string PrimeiroCampo(const wxXmlNode* no)
{
    if (Marca(no) == "element") {
        const std::string nome = Ler(no, "name");
        return nome.empty() ? SemPrefixo(no->GetAttribute("ref")) : nome;
    }
    for (const wxXmlNode* filho = no->GetChildren(); filho; filho = filho->GetNext()) {
        if (filho->GetType() == wxXML_ELEMENT_NODE && Marca(filho) != "annotation") {
            const std::string nome = PrimeiroCampo(filho);
            if (!nome.empty()) {
                return nome;
            }
        }
    }
    return std::string();
}

// ================================================================
// Expressoes dos tipos: "0|0\.[0-9]{2}|[1-9]{1}[0-9]{0,12}(\.[0-9]{2})?" sao 13 digitos e 2 casas
// ================================================================

namespace
{
    // Tamanhos de um texto que a expressao aceita.
    struct Forma
    {
        int minimo = 0, maximo = 0;           // antes do ponto
        int casas_minimo = 0, casas_maximo = 0;
        bool ponto = false;
        bool numerico = true;
        bool fixo = true;                     // so texto literal, sem [0-9]
        bool zero = false;                    // pode comecar com zero
        bool operator<(const Forma& o) const
        {
            return std::tie(minimo, maximo, casas_minimo, casas_maximo, ponto, numerico, fixo, zero) <
                std::tie(o.minimo, o.maximo, o.casas_minimo, o.casas_maximo, o.ponto, o.numerico, o.fixo, o.zero);
        }
    };
    using Formas = std::set<Forma>;

    // Le so o que os schemas usam. O que passar disso lanca NaoLida, e o campo fica como texto.
    class Expressao
    {
    public:
        struct NaoLida {};

        explicit Expressao(const wxString& texto) : texto(texto.ToStdWstring()) {}

        Formas Ler(void)
        {
            const Formas formas = Alternativas();
            if (posicao != texto.size()) {
                throw NaoLida();
            }
            return formas;
        }

    private:
        static constexpr size_t MAXIMO_FORMAS = 500;
        static constexpr int SEM_LIMITE = 100000;
        std::wstring texto;
        size_t posicao = 0;

        bool Tem(wchar_t letra) const { return posicao < texto.size() && texto[posicao] == letra; }

        wchar_t Proxima(void)
        {
            if (posicao >= texto.size()) {
                throw NaoLida();
            }
            return texto[posicao++];
        }

        static Formas Juntar(const Formas& esquerda, const Formas& direita)
        {
            Formas juntas;
            for (const Forma& a : esquerda) {
                for (const Forma& b : direita) {
                    Forma nova = a;
                    nova.numerico = a.numerico && b.numerico && !(a.ponto && b.ponto);
                    nova.fixo = a.fixo && b.fixo;
                    nova.zero = a.maximo == 0 && !a.ponto ? b.zero : a.zero;
                    if (a.ponto) {
                        nova.casas_minimo += b.minimo + b.casas_minimo;
                        nova.casas_maximo += b.maximo + b.casas_maximo;
                    }
                    else {
                        nova.minimo += b.minimo;
                        nova.maximo += b.maximo;
                        nova.casas_minimo = b.casas_minimo;
                        nova.casas_maximo = b.casas_maximo;
                        nova.ponto = b.ponto;
                    }
                    juntas.insert(nova);
                    if (juntas.size() > MAXIMO_FORMAS) {
                        throw NaoLida();
                    }
                }
            }
            return juntas;
        }

        Formas Alternativas(void)
        {
            Formas todas = Sequencia();
            while (Tem('|')) {
                posicao++;
                const Formas outra = Sequencia();
                todas.insert(outra.begin(), outra.end());
            }
            return todas;
        }

        Formas Sequencia(void)
        {
            Formas formas = { Forma() };
            while (posicao < texto.size() && !Tem('|') && !Tem(')')) {
                formas = Juntar(formas, Repetir());
            }
            return formas;
        }

        int Numero(void)
        {
            int numero = 0;
            bool algum = false;
            while (posicao < texto.size() && texto[posicao] >= '0' && texto[posicao] <= '9') {
                numero = std::min(numero * 10 + (texto[posicao++] - '0'), SEM_LIMITE);
                algum = true;
            }
            if (!algum) {
                throw NaoLida();
            }
            return numero;
        }

        Formas Repetir(void)
        {
            const bool grupo = Tem('(');
            const Formas uma = Atomo();
            int minimo = 1, maximo = 1;
            if (Tem('?')) {
                posicao++;
                minimo = 0;
            }
            else if (Tem('*') || Tem('+')) {
                minimo = Proxima() == '+' ? 1 : 0;
                maximo = SEM_LIMITE;
            }
            else if (Tem('{')) {
                posicao++;
                minimo = maximo = Numero();
                if (Tem(',')) {
                    posicao++;
                    maximo = Tem('}') ? SEM_LIMITE : Numero();
                }
                if (Proxima() != '}') {
                    throw NaoLida();
                }
            }
            if (minimo == 1 && maximo == 1) {
                return uma;
            }
            Forma forma = *uma.begin();
            if (!grupo && !forma.ponto) { // um caractere so: basta multiplicar
                forma.minimo = minimo;
                forma.maximo = maximo;
                return { forma };
            }
            if (maximo > 20) {
                throw NaoLida();
            }
            Formas todas;
            Formas acumulada = { Forma() };
            for (int vezes = 0; vezes <= maximo; vezes++) {
                if (vezes > 0) {
                    acumulada = Juntar(acumulada, uma);
                }
                if (vezes >= minimo) {
                    todas.insert(acumulada.begin(), acumulada.end());
                }
            }
            return todas;
        }

        static Formas Caractere(bool numerico, bool fixo, bool zero)
        {
            Forma forma;
            forma.minimo = forma.maximo = 1;
            forma.numerico = numerico;
            forma.fixo = fixo;
            forma.zero = zero;
            return { forma };
        }

        Formas Atomo(void)
        {
            const wchar_t letra = Proxima();
            if (letra == '(') {
                const Formas dentro = Alternativas();
                if (Proxima() != ')') {
                    throw NaoLida();
                }
                return dentro;
            }
            if (letra == '[') {
                bool numerico = true, zero = false, algum = false;
                while (!Tem(']') || !algum) {
                    wchar_t valor = Proxima();
                    if (valor == '\\') {
                        valor = Proxima();
                        numerico = numerico && valor == 'd';
                        zero = zero || valor == 'd';
                    }
                    else if (valor != '-' || !algum) { // o traco do meio e um intervalo
                        numerico = numerico && valor >= '0' && valor <= '9';
                        zero = zero || valor == '0';
                    }
                    algum = true;
                }
                posicao++;
                return Caractere(numerico, false, zero);
            }
            if (letra == '\\') {
                const wchar_t valor = Proxima();
                if (valor == '.') {
                    Forma ponto;
                    ponto.ponto = true;
                    return { ponto };
                }
                return Caractere(valor == 'd', valor != 'd', valor == 'd');
            }
            if (letra == '.') {
                return Caractere(false, false, false);
            }
            const bool digito = letra >= '0' && letra <= '9';
            return Caractere(digito, true, letra == '0');
        }
    };
}

// Completa o campo com o que da para saber pelas expressoes.
static void LerPadrao(const std::vector<std::string>& padroes, Json& campo)
{
    Formas formas;
    try {
        for (const std::string& padrao : padroes) {
            const Formas lidas = Expressao(wxString::FromUTF8(padrao)).Ler();
            formas.insert(lidas.begin(), lidas.end());
        }
    }
    catch (const Expressao::NaoLida&) {
        return; // fica como texto, com o padrao gravado
    }
    if (formas.empty()) {
        return;
    }
    bool numerico = true, ponto = false, fixo = true, zero = false;
    int minimo = formas.begin()->minimo, maximo = 0, casas_minimo = 0, casas = 0;
    for (const Forma& forma : formas) {
        numerico = numerico && forma.numerico;
        fixo = fixo && forma.fixo;
        zero = zero || (forma.zero && forma.maximo > 1);
        minimo = std::min(minimo, forma.minimo);
        maximo = std::max(maximo, forma.maximo);
        if (forma.ponto) {
            casas_minimo = ponto ? std::min(casas_minimo, forma.casas_minimo) : forma.casas_minimo;
            casas = std::max(casas, forma.casas_maximo);
            ponto = true;
        }
    }
    if (numerico && ponto && !fixo) {
        campo["tipo"] = "decimal";
        campo["inteiros"] = maximo;
        campo["casas"] = casas;
        campo["casas_minimas"] = casas_minimo;
        return;
    }
    if (ponto || maximo >= 10000) {
        return;
    }
    if (numerico && !fixo && !zero && minimo <= 1) { // com tamanho fixo e um codigo, e nao uma quantidade
        campo["tipo"] = "inteiro";
        campo["tamanho"] = maximo;
        return;
    }
    if (!campo.contains("minimo") && minimo > 0) {
        campo["minimo"] = minimo;
    }
    if (!campo.contains("tamanho")) {
        campo["tamanho"] = maximo;
    }
    if (numerico) {
        campo["so_numeros"] = true;
    }
}

// Procura na descricao o texto de cada valor: "1-Venda presencial; 2=Internet". So
// aceita o codigo inteiro, no comeco ou depois de um separador.
static Json OpcoesDaLista(const std::vector<std::string>& valores, const std::string& descricao)
{
    const wxString texto = wxString::FromUTF8(descricao);
    struct Achado
    {
        size_t inicio;   // do codigo
        size_t conteudo; // do texto dele
    };
    std::map<std::string, Achado> achados;
    std::set<size_t> inicios;
    size_t depois = 0;
    for (const std::string& valor : valores) {
        const wxString codigo = wxString::FromUTF8(valor);
        for (size_t onde = texto.find(codigo); onde != wxString::npos; onde = texto.find(codigo, onde + 1)) {
            if (onde > 0 && !wxString(" ;:,.(").Contains(texto[onde - 1])) {
                continue;
            }
            size_t fim = onde + codigo.length();
            while (fim < texto.length() && texto[fim] == ' ') {
                fim++;
            }
            if (fim >= texto.length() || !wxString(L"-=–").Contains(texto[fim])) {
                continue;
            }
            // Na ordem da lista, para nao pegar um numero que esta no texto de outro valor.
            if (onde < depois) {
                continue;
            }
            achados[valor] = { onde, fim + 1 };
            inicios.insert(onde);
            depois = fim + 1;
            break;
        }
    }
    Json opcoes = Json::array();
    for (const std::string& valor : valores) {
        Json opcao = { { "valor", valor } };
        const auto achado = achados.find(valor);
        if (achado != achados.end()) {
            const auto proximo = inicios.upper_bound(achado->second.inicio);
            wxString trecho = texto.substr(achado->second.conteudo,
                proximo == inicios.end() ? wxString::npos : *proximo - achado->second.conteudo);
            trecho = trecho.BeforeFirst(';');
            while (!trecho.empty() && wxString(" .,;:(").Contains(trecho.Last())) {
                trecho.RemoveLast();
            }
            trecho.Trim(false);
            // O parentese que fecha a lista toda: "(0 - entrada; 1 - saída)".
            if (trecho.EndsWith(")") && trecho.Freq(')') > trecho.Freq('(')) {
                trecho.RemoveLast();
            }
            if (!trecho.empty()) {
                opcao["texto"] = trecho.utf8_string();
            }
        }
        opcoes.push_back(std::move(opcao));
    }
    return opcoes;
}

// Ha mais de um jeito de escrever a mesma expressao: "[0-9]{1}" e "[0-9]", " *" e " {0,}".
static wxString PadraoIgual(const Json& campo)
{
    wxString texto;
    if (campo.contains("padrao")) {
        for (const Json& padrao : campo["padrao"]) {
            texto += (texto.empty() ? "" : "|") + wxString::FromUTF8(padrao.get<std::string>());
        }
    }
    texto.Replace("{0,}", "*");
    texto.Replace("{1,}", "+");
    texto.Replace("{1}", "");
    return texto;
}

ClassSchemaNFe::ClassSchemaNFe(Arquivos arquivos) : arquivos(std::move(arquivos))
{
}

static std::string LerTudo(wxInputStream& entrada, const wxString& nome)
{
    std::string conteudo;
    char bloco[16384];
    while (entrada.CanRead()) {
        entrada.Read(bloco, sizeof(bloco));
        conteudo.append(bloco, entrada.LastRead());
        if (conteudo.size() > MAXIMO_ARQUIVO) {
            throw ERPException(wxString::Format(L"O arquivo \"%s\" é grande demais para um schema da NF-e.", nome));
        }
        if (entrada.LastRead() == 0) {
            break;
        }
    }
    const wxStreamError erro = entrada.GetLastError();
    if (erro != wxSTREAM_NO_ERROR && erro != wxSTREAM_EOF) {
        throw ERPException(wxString::Format(L"Não foi possível ler \"%s\". O arquivo pode estar danificado.", nome));
    }
    return conteudo;
}

ClassSchemaNFe::Arquivos ClassSchemaNFe::LerZip(const wxString& arquivo)
{
    wxFFileInputStream entrada(arquivo);
    if (!entrada.IsOk()) {
        throw ERPException(wxString::Format(L"Não foi possível abrir o arquivo \"%s\".", arquivo));
    }
    // O pacote pode ter pastas, e outros schemas em cada uma.
    wxZipInputStream zip(entrada);
    std::map<wxString, Arquivos> pastas;
    while (const std::unique_ptr<wxZipEntry> item{ zip.GetNextEntry() }) {
        const wxString nome = item->GetInternalName();
        if (!item->IsDir() && nome.Lower().EndsWith(".xsd")) {
            pastas[nome.Contains("/") ? nome.BeforeLast('/') : wxString()][nome.AfterLast('/')] = LerTudo(zip, nome);
        }
    }
    const Arquivos* achada = nullptr;
    for (const auto& pasta : pastas) {
        if (!pasta.second.count(SCHEMA_PRINCIPAL)) {
            continue;
        }
        if (achada) {
            throw ERPException(wxString::Format(
                L"O arquivo \"%s\" tem o %s em mais de uma pasta. Extraia o pacote e abra o %s da versão que você quer.",
                arquivo, SCHEMA_PRINCIPAL, SCHEMA_PRINCIPAL));
        }
        achada = &pasta.second;
    }
    if (!achada) {
        throw ERPException(wxString::Format(
            L"O arquivo \"%s\" não tem o %s. Baixe o pacote de schemas da NF-e no Portal da NF-e.", arquivo, SCHEMA_PRINCIPAL));
    }
    return *achada;
}

ClassSchemaNFe::Arquivos ClassSchemaNFe::LerPasta(const wxString& arquivo)
{
    const wxFileName principal(arquivo);
    if (!principal.GetFullName().IsSameAs(SCHEMA_PRINCIPAL, false)) {
        throw ERPException(wxString::Format(L"Escolha o arquivo %s do pacote. Ele abre os outros schemas da nota.", SCHEMA_PRINCIPAL));
    }
    Arquivos lidos;
    wxArrayString nomes;
    wxDir::GetAllFiles(principal.GetPath(), &nomes, "*.xsd", wxDIR_FILES);
    for (const wxString& nome : nomes) {
        wxFFileInputStream entrada(nome);
        if (!entrada.IsOk()) {
            throw ERPException(wxString::Format(L"Não foi possível abrir o arquivo \"%s\".", nome));
        }
        lidos[wxFileName(nome).GetFullName()] = LerTudo(entrada, nome);
    }
    return lidos;
}

Json ClassSchemaNFe::Abrir(const wxString& arquivo)
{
    wxLogNull sem_log; // a falha e mostrada por quem chamou
    const wxFileName nome(arquivo);
    const wxString extensao = nome.GetExt().Lower();
    if (extensao == "json") {
        const Json catalogo = LerJson(arquivo);
        if (!catalogo.is_object() || !catalogo.contains("campos") || !catalogo["campos"].is_array() ||
            !catalogo.contains("situacoes") || !catalogo["situacoes"].is_array()) {
            throw ERPException(wxString::Format(L"O arquivo \"%s\" não é um catálogo da NF-e.", arquivo));
        }
        if (catalogo.value("versao", Json()) != 1) {
            throw ERPException(L"A versão do catálogo não é conhecida por este programa.");
        }
        for (const Json& campo : catalogo["campos"]) {
            if (!campo.is_object() || !campo.contains("caminho") || !campo["caminho"].is_string() ||
                !campo.contains("tipo") || !campo["tipo"].is_string()) {
                throw ERPException(wxString::Format(L"O catálogo \"%s\" tem um campo sem caminho ou sem tipo.", arquivo));
            }
        }
        return catalogo;
    }
    ClassSchemaNFe schema(extensao == "zip" ? LerZip(arquivo) : LerPasta(arquivo));
    return schema.Catalogo(extensao == "zip" ? nome.GetFullName() : nome.GetDirs().empty() ? nome.GetFullName() : nome.GetDirs().Last());
}

// ================================================================
// Catalogo
// ================================================================

void ClassSchemaNFe::LerSchema(const wxString& nome)
{
    if (lidos.count(nome)) {
        return;
    }
    const auto arquivo = arquivos.find(nome);
    if (arquivo == arquivos.end()) {
        throw ERPException(wxString::Format(L"Falta o arquivo \"%s\" no pacote de schemas.", nome));
    }
    wxMemoryInputStream entrada(arquivo->second.data(), arquivo->second.size());
    std::unique_ptr<wxXmlDocument> documento = std::make_unique<wxXmlDocument>();
    if (!documento->Load(entrada) || !documento->GetRoot() || Marca(documento->GetRoot()) != "schema") {
        throw ERPException(wxString::Format(L"O arquivo \"%s\" não é um schema válido.", nome));
    }
    const wxXmlNode* raiz = documento->GetRoot();
    lidos[nome] = std::move(documento); // antes dos includes, que podem se repetir

    for (const wxXmlNode* no = raiz->GetChildren(); no; no = no->GetNext()) {
        if (no->GetType() != wxXML_ELEMENT_NODE) {
            continue;
        }
        const std::string marca = Marca(no);
        if (marca == "include") {
            LerSchema(no->GetAttribute("schemaLocation").AfterLast('/'));
        }
        else if (marca == "complexType" || marca == "simpleType") {
            // O "import" fica de fora: e a assinatura, montada pelo programa e nao pelo catalogo.
            if (!tipos.emplace(Ler(no, "name"), no).second) {
                throw ERPException(wxString::Format(L"O tipo \"%s\" aparece mais de uma vez nos schemas.", no->GetAttribute("name")));
            }
        }
    }
}

// Tipo de um elemento ou de um atributo, declarado nele ou pelo nome. Os do proprio XSD, como
// xs:string, devolvem nullptr.
const wxXmlNode* ClassSchemaNFe::Tipo(const wxXmlNode* no, std::string& nome) const
{
    nome = SemPrefixo(no->GetAttribute("type"));
    if (nome.empty()) {
        const wxXmlNode* tipo = Filho(no, "complexType");
        return tipo ? tipo : Filho(no, "simpleType");
    }
    const auto tipo = tipos.find(nome);
    if (tipo != tipos.end()) {
        return tipo->second;
    }
    const wxString prefixo = no->GetAttribute("type").BeforeFirst(':');
    if (prefixo != "xs" && prefixo != "xsd") {
        throw ERPException(wxString::Format(L"O tipo \"%s\" não está nos schemas.", no->GetAttribute("type")));
    }
    return nullptr;
}

Json ClassSchemaNFe::Catalogo(const wxString& origem)
{
    LerSchema(SCHEMA_PRINCIPAL);
    const auto nota = tipos.find("TNFe");
    if (nota == tipos.end()) {
        throw ERPException(L"O schema não tem o tipo TNFe, que é a nota.");
    }
    const wxXmlNode* sequencia = Filho(nota->second, "sequence");
    bool achou = false;
    for (const wxXmlNode* no = sequencia ? sequencia->GetChildren() : nullptr; no; no = no->GetNext()) {
        if (no->GetType() != wxXML_ELEMENT_NODE || Marca(no) != "element" || no->HasAttribute("ref")) {
            continue; // ref: a assinatura
        }
        if (Ler(no, "name") == "infNFe") {
            std::string nome;
            const wxXmlNode* tipo = Tipo(no, nome);
            if (!tipo || Marca(tipo) != "complexType") {
                NaoConhecido(no, "infNFe");
            }
            Grupo(tipo, std::string(), 0);
            achou = true;
        }
        else {
            const size_t inicio = campos.size();
            Elemento(no, std::string(), Json::array(), 0);
            campos[inicio]["fora_infnfe"] = true;
        }
    }
    if (!achou) {
        throw ERPException(L"O schema não tem o grupo infNFe, com os dados da nota.");
    }
    Json catalogo;
    catalogo["versao"] = 1;
    catalogo["origem"] = origem.utf8_string();
    catalogo["situacoes"] = Situacoes(campos);
    catalogo["campos"] = std::move(campos);
    return catalogo;
}

void ClassSchemaNFe::Grupo(const wxXmlNode* tipo, const std::string& pasta, int nivel)
{
    if (nivel > MAXIMO_NIVEL) {
        throw ERPException(wxString::Format(L"O grupo \"%s\" do schema tem níveis demais.", wxString::FromUTF8(pasta)));
    }
    // No XML, os atributos vem antes do conteudo.
    for (const wxXmlNode* no = tipo->GetChildren(); no; no = no->GetNext()) {
        if (no->GetType() == wxXML_ELEMENT_NODE && Marca(no) == "attribute") {
            Atributo(no, pasta);
        }
    }
    for (const wxXmlNode* no = tipo->GetChildren(); no; no = no->GetNext()) {
        if (no->GetType() != wxXML_ELEMENT_NODE) {
            continue;
        }
        const std::string marca = Marca(no);
        if (marca == "sequence" || marca == "choice") {
            Conteudo(no, pasta, Json::array(), nivel);
        }
        else if (marca != "attribute" && marca != "annotation") {
            NaoConhecido(no, pasta);
        }
    }
}

// Uma sequencia ou uma escolha, com o que tem dentro.
void ClassSchemaNFe::Conteudo(const wxXmlNode* no, const std::string& pasta, const Json& condicoes, int nivel)
{
    if (nivel > MAXIMO_NIVEL) {
        throw ERPException(wxString::Format(L"O grupo \"%s\" do schema tem níveis demais.", wxString::FromUTF8(pasta)));
    }
    const bool escolha = Marca(no) == "choice";
    const int maximo = Quantidade(no, "maxOccurs");
    const bool opcional = Ler(no, "minOccurs") == "0";
    Json dentro = condicoes;
    if (opcional || maximo != 1) {
        if (!escolha || maximo != 1) {
            Json conjunto = { { "tipo", "conjunto" }, { "id", PrimeiroCampo(no) } };
            if (!opcional) {
                conjunto["obrigatorio"] = true;
            }
            if (maximo != 1) {
                conjunto["maximo"] = maximo;
            }
            dentro.push_back(std::move(conjunto));
        }
    }
    for (const wxXmlNode* filho = no->GetChildren(); filho; filho = filho->GetNext()) {
        if (filho->GetType() != wxXML_ELEMENT_NODE) {
            continue;
        }
        const std::string marca = Marca(filho);
        if (marca == "annotation") {
            continue;
        }
        Json deste = dentro;
        if (escolha) {
            deste.push_back({ { "tipo", "escolha" }, { "id", PrimeiroCampo(no) }, { "opcao", PrimeiroCampo(filho) },
                { "obrigatoria", !opcional } });
        }
        if (marca == "element") {
            Elemento(filho, pasta, deste, nivel);
        }
        else if (marca == "sequence" || marca == "choice") {
            Conteudo(filho, pasta, deste, nivel + 1);
        }
        else {
            NaoConhecido(filho, pasta);
        }
    }
}

void ClassSchemaNFe::Elemento(const wxXmlNode* no, const std::string& pasta, const Json& condicoes, int nivel)
{
    if (no->HasAttribute("ref")) {
        NaoConhecido(no, pasta);
    }
    std::string nome_tipo;
    const wxXmlNode* tipo = Tipo(no, nome_tipo);
    const bool grupo = tipo && Marca(tipo) == "complexType";
    std::string descricao = Descricao(no);
    if (descricao.empty() && tipo) {
        descricao = Descricao(tipo);
    }

    Json campo;
    campo["caminho"] = pasta + Ler(no, "name");
    campo["tipo"] = grupo ? "grupo" : "texto";
    if (!grupo) {
        Valor(tipo, nome_tipo, descricao, campo);
    }
    campo["requerido"] = Ler(no, "minOccurs") != "0";
    const int maximo = Quantidade(no, "maxOccurs");
    if (maximo != 1) {
        campo["maximo"] = maximo;
    }
    if (!condicoes.empty()) {
        campo["condicoes"] = condicoes;
    }
    if (!nome_tipo.empty()) {
        campo["tipo_xsd"] = nome_tipo;
    }
    if (!descricao.empty()) {
        campo["descricao"] = descricao;
    }
    const std::string caminho = campo["caminho"];
    campos.push_back(std::move(campo));
    if (grupo) {
        Grupo(tipo, caminho + "/", nivel + 1);
    }
}

void ClassSchemaNFe::Atributo(const wxXmlNode* no, const std::string& pasta)
{
    std::string nome_tipo;
    const wxXmlNode* tipo = Tipo(no, nome_tipo);
    const std::string descricao = Descricao(no);
    Json campo;
    campo["caminho"] = pasta + "@" + Ler(no, "name");
    campo["tipo"] = "texto";
    Valor(tipo, nome_tipo, descricao, campo);
    campo["requerido"] = Ler(no, "use") == "required";
    if (!nome_tipo.empty()) {
        campo["tipo_xsd"] = nome_tipo;
    }
    if (!descricao.empty()) {
        campo["descricao"] = descricao;
    }
    campos.push_back(std::move(campo));
}

// Tipo, tamanho e opcoes de um campo. Um tipo restringe outro: vale o que esta mais perto do campo.
void ClassSchemaNFe::Valor(const wxXmlNode* tipo, const std::string& nome_tipo, const std::string& descricao, Json& campo) const
{
    std::vector<std::string> valores;
    std::vector<std::string> padroes;
    std::string base = nome_tipo;
    int niveis = 0;
    while (tipo) {
        const wxXmlNode* restricao = Filho(tipo, "restriction");
        if (!restricao || ++niveis > MAXIMO_NIVEL) {
            NaoConhecido(tipo, campo["caminho"].get<std::string>());
        }
        std::vector<std::string> daqui;
        for (const wxXmlNode* no = restricao->GetChildren(); no; no = no->GetNext()) {
            if (no->GetType() != wxXML_ELEMENT_NODE) {
                continue;
            }
            const std::string marca = Marca(no);
            const std::string valor = Ler(no, "value");
            if (marca == "enumeration") {
                if (padroes.empty() && std::find(valores.begin(), valores.end(), valor) == valores.end()) {
                    valores.push_back(valor);
                }
            }
            else if (marca == "pattern") {
                daqui.push_back(valor);
            }
            else if (marca == "minLength" || marca == "maxLength" || marca == "length") {
                const int tamanho = Quantidade(no, "value");
                if (marca != "maxLength" && !campo.contains("minimo")) {
                    campo["minimo"] = tamanho;
                }
                if (marca != "minLength" && !campo.contains("tamanho")) {
                    campo["tamanho"] = tamanho;
                }
            }
            else if (marca != "whiteSpace" && marca != "minInclusive" && marca != "maxInclusive" && marca != "annotation") {
                NaoConhecido(no, campo["caminho"].get<std::string>());
            }
        }
        if (padroes.empty() && valores.empty()) {
            padroes = daqui;
        }
        const wxString nome_base = restricao->GetAttribute("base");
        base = SemPrefixo(nome_base);
        const auto proximo = tipos.find(base);
        const bool do_xsd = nome_base.StartsWith("xs:") || nome_base.StartsWith("xsd:");
        if (proximo == tipos.end() && !do_xsd) {
            throw ERPException(wxString::Format(L"O tipo \"%s\" não está nos schemas.", nome_base));
        }
        tipo = proximo == tipos.end() || do_xsd ? nullptr : proximo->second;
    }

    if (!valores.empty()) {
        campo["tipo"] = "lista";
        campo["opcoes"] = OpcoesDaLista(valores, descricao);
        campo.erase("minimo");
        campo.erase("tamanho");
        return;
    }
    if (base == "gYearMonth") {
        campo["tipo"] = "mes";
    }
    else if (padroes.size() == 1 && padroes[0].compare(0, 5, "(((20") == 0) { // a data, com os anos bissextos
        campo["tipo"] = padroes[0].find(")T(") != std::string::npos ? "data_hora" : "data";
    }
    else {
        LerPadrao(padroes, campo);
    }
    if (!padroes.empty()) {
        campo["padrao"] = padroes;
    }
}

// O grupo de cada CST: o que tem um campo CST ou CSOSN com os valores que ele aceita. No IBS e na CBS
// o schema nao tem os valores, so o formato, e quem diz o grupo e a tabela de cClassTrib.
Json ClassSchemaNFe::Situacoes(const Json& campos)
{
    Json situacoes = Json::array();
    for (const Json& campo : campos) {
        const std::string& caminho = campo["caminho"].get_ref<const std::string&>();
        const size_t barra = caminho.rfind('/');
        if (barra == std::string::npos || !campo.contains("opcoes")) {
            continue;
        }
        const std::string nome = caminho.substr(barra + 1);
        if (nome != "CST" && nome != "CSOSN") {
            continue;
        }
        const std::string grupo = caminho.substr(0, barra);
        const std::string imposto = grupo.substr(0, grupo.rfind('/'));
        for (const Json& opcao : campo["opcoes"]) {
            const Json situacao = { { "imposto", imposto.substr(imposto.rfind('/') + 1) }, { "campo", nome },
                { "valor", opcao["valor"] }, { "grupo", grupo } };
            // O IPI aparece duas vezes no schema: com o ICMS e com o ISSQN.
            if (std::find(situacoes.begin(), situacoes.end(), situacao) == situacoes.end()) {
                situacoes.push_back(situacao);
            }
        }
    }
    return situacoes;
}

// ================================================================
// Comparacao
// ================================================================

static wxString Texto(const Json& valor)
{
    return valor.is_string() ? wxString::FromUTF8(valor.get<std::string>()) : TextoDoJson(valor);
}

wxString ClassSchemaNFe::Tamanho(const Json& campo)
{
    if (campo.contains("casas")) {
        const int casas = campo["casas"], minimas = campo.value("casas_minimas", casas);
        return wxString::Format(minimas == casas ? L"%d + %d casas" : L"%d + até %d casas", campo.value("inteiros", 0), casas);
    }
    if (!campo.contains("tamanho")) {
        return wxEmptyString;
    }
    const int tamanho = campo["tamanho"], minimo = campo.value("minimo", tamanho);
    return minimo == tamanho || campo["tipo"] != "texto" ? wxString::Format("%d", tamanho) : wxString::Format("%d a %d", minimo, tamanho);
}

wxString ClassSchemaNFe::Obrigatorio(const Json& campo)
{
    if (!campo.value("requerido", false)) {
        return L"Não";
    }
    return campo.contains("condicoes") ? L"Conforme a condição" : L"Sim";
}

wxString ClassSchemaNFe::Condicoes(const Json& campo)
{
    wxString texto;
    if (!campo.contains("condicoes")) {
        return texto;
    }
    for (const Json& condicao : campo["condicoes"]) {
        if (!texto.empty()) {
            texto += "; ";
        }
        if (condicao["tipo"] == "escolha") {
            texto += wxString::Format(condicao.value("obrigatoria", true) ? L"escolha de %s: opção %s" : L"escolha opcional de %s: opção %s",
                Texto(condicao["id"]), Texto(condicao["opcao"]));
        }
        else {
            texto += wxString::Format(condicao.value("obrigatorio", false) ? L"conjunto de %s" : L"conjunto opcional de %s", Texto(condicao["id"]));
            if (condicao.contains("maximo")) {
                const int maximo = condicao["maximo"];
                texto += maximo ? wxString::Format(L", até %d vezes", maximo) : wxString(L", sem limite de vezes");
            }
        }
    }
    return texto;
}

wxString ClassSchemaNFe::Opcoes(const Json& campo)
{
    wxString texto;
    if (campo.contains("opcoes")) {
        for (const Json& opcao : campo["opcoes"]) {
            texto += (texto.empty() ? "" : "; ") + Texto(opcao["valor"]);
            if (opcao.contains("texto")) {
                texto += " " + Texto(opcao["texto"]);
            }
        }
    }
    return texto;
}

// Os que continuam na mesma ordem: a maior sequencia crescente. O resto mudou de lugar.
static std::set<size_t> NaMesmaOrdem(const std::vector<size_t>& posicoes)
{
    std::vector<size_t> finais;
    std::vector<size_t> anterior(posicoes.size(), posicoes.size());
    for (size_t i = 0; i < posicoes.size(); i++) {
        const auto lugar = std::lower_bound(finais.begin(), finais.end(), i,
            [&](size_t a, size_t b) { return posicoes[a] < posicoes[b]; });
        if (lugar != finais.begin()) {
            anterior[i] = *(lugar - 1);
        }
        if (lugar == finais.end()) {
            finais.push_back(i);
        }
        else {
            *lugar = i;
        }
    }
    std::set<size_t> mesmos;
    for (size_t i = finais.empty() ? posicoes.size() : finais.back(); i < posicoes.size(); i = anterior[i]) {
        mesmos.insert(i);
    }
    return mesmos;
}

std::vector<ClassSchemaNFe::Diferenca> ClassSchemaNFe::Comparar(const Json& anterior, const Json& novo)
{
    // Caminho repetido no mesmo grupo e reconhecido pela vez em que aparece.
    using Chave = std::pair<std::string, int>;
    const auto chaves = [](const Json& catalogo) {
        std::map<std::string, int> vezes;
        std::vector<Chave> lista;
        for (const Json& campo : catalogo["campos"]) {
            const std::string caminho = campo["caminho"];
            lista.emplace_back(caminho, vezes[caminho]++);
        }
        return lista;
    };
    const std::vector<Chave> antigas = chaves(anterior), novas = chaves(novo);
    std::map<Chave, size_t> onde;
    for (size_t i = 0; i < antigas.size(); i++) {
        onde[antigas[i]] = i;
    }

    const auto resumo = [](const Json& campo) {
        const wxString tamanho = Tamanho(campo);
        const wxString tipo = Texto(campo["tipo"]);
        return tamanho.empty() ? tipo : tipo + ", " + tamanho;
    };
    const auto vezes = [](const Json& campo) {
        const int maximo = campo.value("maximo", 1);
        return maximo ? wxString::Format("%d", maximo) : wxString("sem limite");
    };

    std::vector<Diferenca> diferencas;
    std::set<Chave> continuam;
    std::vector<size_t> posicoes, comuns; // no anterior e no novo
    for (size_t i = 0; i < novas.size(); i++) {
        const auto antiga = onde.find(novas[i]);
        if (antiga != onde.end()) {
            continuam.insert(novas[i]);
            posicoes.push_back(antiga->second);
            comuns.push_back(i);
        }
    }
    std::set<size_t> mudaram_de_lugar;
    const std::set<size_t> mesmos = NaMesmaOrdem(posicoes);
    for (size_t i = 0; i < comuns.size(); i++) {
        if (!mesmos.count(i)) {
            mudaram_de_lugar.insert(comuns[i]);
        }
    }

    for (size_t i = 0; i < novas.size(); i++) {
        const Json& campo = novo["campos"][i];
        const wxString caminho = wxString::FromUTF8(novas[i].first);
        if (!continuam.count(novas[i])) {
            diferencas.push_back({ "Entrou", caminho, resumo(campo) + L"; obrigatório: " + Obrigatorio(campo).Lower() });
            continue;
        }
        const Json& antes = anterior["campos"][onde[novas[i]]];
        wxString detalhe;
        const auto mudou = [&](const wxString& nome, const wxString& de, const wxString& para) {
            if (de != para) {
                detalhe += (detalhe.empty() ? "" : "; ") + wxString::Format(L"%s: de \"%s\" para \"%s\"", nome, de, para);
            }
        };
        const auto diferente = [&](const char* nome) { return antes.value(nome, Json()) != campo.value(nome, Json()); };
        const auto avisar = [&](const wxString& texto) { detalhe += (detalhe.empty() ? "" : "; ") + texto; };
        mudou("tipo", resumo(antes), resumo(campo));
        mudou(L"obrigatório", Obrigatorio(antes), Obrigatorio(campo));
        mudou(L"máximo de vezes", vezes(antes), vezes(campo));
        mudou(L"condição", Condicoes(antes), Condicoes(campo));
        if (diferente("opcoes")) {
            const auto valores = [](const Json& de) {
                std::vector<std::string> lista;
                for (const Json& opcao : de.value("opcoes", Json::array())) {
                    lista.push_back(opcao["valor"]);
                }
                return lista;
            };
            const std::vector<std::string> de = valores(antes), para = valores(campo);
            const auto faltam = [](const std::vector<std::string>& lista, const std::vector<std::string>& em) {
                wxString texto;
                for (const std::string& valor : lista) {
                    if (std::find(em.begin(), em.end(), valor) == em.end()) {
                        texto += (texto.empty() ? "" : ", ") + wxString::FromUTF8(valor);
                    }
                }
                return texto;
            };
            const wxString entraram = faltam(para, de), sairam = faltam(de, para);
            if (!entraram.empty()) {
                avisar(L"opções que entraram: " + entraram);
            }
            if (!sairam.empty()) {
                avisar(L"opções que saíram: " + sairam);
            }
            if (entraram.empty() && sairam.empty() && de != para) {
                avisar(L"ordem das opções");
            }
        }
        if (campo["tipo"] != "data" && campo["tipo"] != "data_hora") {
            mudou(L"formato aceito", PadraoIgual(antes), PadraoIgual(campo));
        }
        else if (PadraoIgual(antes) != PadraoIgual(campo)) {
            avisar(L"formato aceito"); // a expressao de uma data nao da para ler
        }
        if (mudaram_de_lugar.count(i)) {
            avisar(L"lugar no XML");
        }
        if (diferente("descricao")) {
            avisar(L"descrição");
        }
        if (!detalhe.empty()) {
            diferencas.push_back({ "Mudou", caminho, detalhe });
        }
    }
    for (size_t i = 0; i < antigas.size(); i++) {
        if (!continuam.count(antigas[i])) {
            diferencas.push_back({ "Saiu", wxString::FromUTF8(antigas[i].first), resumo(anterior["campos"][i]) });
        }
    }
    return diferencas;
}

// Os campos do catalogo em um caminho do layout, em que * vale por um nivel.
static std::vector<const Json*> NoCaminho(const Json& catalogo, const wxString& caminho)
{
    std::vector<const Json*> achados;
    for (const Json& campo : catalogo["campos"]) {
        const wxString atual = Texto(campo["caminho"]);
        if (campo["tipo"] != "grupo" && atual.Freq('/') == caminho.Freq('/') && atual.Matches(caminho)) {
            achados.push_back(&campo);
        }
    }
    return achados;
}

// Toda nota tem o campo. O que so e exigido dentro de um grupo opcional, como os de cada CST, fica de
// fora: quem confere e a emissao, que sabe quais grupos a nota tem.
static bool SempreExigido(const Json& catalogo, const std::vector<const Json*>& campos)
{
    for (const Json* campo : campos) {
        if (!campo->value("requerido", false) || campo->contains("condicoes")) {
            return false;
        }
        const wxString caminho = Texto((*campo)["caminho"]);
        for (const Json& grupo : catalogo["campos"]) {
            if (grupo["tipo"] == "grupo" && caminho.StartsWith(Texto(grupo["caminho"]) + "/") &&
                (!grupo.value("requerido", false) || grupo.contains("condicoes"))) {
                return false;
            }
        }
    }
    return true;
}

static wxString CompletarTamanhos(Json& no, const std::vector<const Json*>& campos)
{
    int maximo = 0;
    int minimo = -1;
    for (const Json* campo : campos) { // vale o mais folgado: o campo pode ir para mais de um lugar
        const int tamanho = campo->value("tamanho", 0);
        if (tamanho == 0) {
            return wxString();
        }
        maximo = std::max(maximo, tamanho);
        const int menor = (*campo)["tipo"] == "texto" ? campo->value("minimo", 0) : 0;
        minimo = minimo < 0 ? menor : std::min(minimo, menor);
    }
    wxString detalhe;
    const int maximo_atual = no.value("tamanho_maximo", 0);
    if (maximo_atual == 0 || maximo_atual > maximo) {
        no["tamanho_maximo"] = maximo;
        detalhe = wxString::Format(L"tamanho máximo %d", maximo);
    }
    if (minimo > 1 && no.value("tamanho_minimo", 0) < minimo) {
        no["tamanho_minimo"] = minimo;
        detalhe += (detalhe.empty() ? "" : "; ") + wxString::Format(L"tamanho mínimo %d", minimo);
    }
    return detalhe;
}

static wxString CompletarOpcoes(Json& no, const std::vector<const Json*>& campos)
{
    std::vector<std::pair<wxString, wxString>> aceitas; // codigo e texto
    for (const Json* campo : campos) {
        if (!campo->contains("opcoes")) {
            return wxString();
        }
        for (const Json& opcao : (*campo)["opcoes"]) {
            const wxString valor = Texto(opcao["valor"]);
            if (std::none_of(aceitas.begin(), aceitas.end(), [&](const auto& aceita) { return aceita.first == valor; })) {
                aceitas.push_back({ valor, opcao.contains("texto") ? Texto(opcao["texto"]) : wxString() });
            }
        }
    }
    Json& opcoes = no["opcoes"];
    const bool numero = !opcoes.empty() && opcoes[0]["valor"].is_number();
    // Os nomes novos seguem os que ja estao la: "16 Olimpiadas" ou so "Olimpiadas".
    const bool com_codigo = opcoes.empty() ||
        Texto(opcoes[0].value("caption", Json(""))).StartsWith(Texto(opcoes[0]["valor"]) + " ");
    wxString entraram, sairam;
    for (const Json& opcao : opcoes) {
        const wxString valor = Texto(opcao["valor"]);
        if (std::none_of(aceitas.begin(), aceitas.end(), [&](const auto& aceita) { return aceita.first == valor; })) {
            sairam += (sairam.empty() ? "" : ", ") + valor;
        }
    }
    for (const auto& [valor, texto] : aceitas) {
        const wxString codigo = valor;
        if (std::any_of(opcoes.begin(), opcoes.end(), [&](const Json& opcao) { return Texto(opcao["valor"]) == codigo; })) {
            continue;
        }
        long inteiro = 0;
        opcoes.push_back({ { "valor", numero && codigo.ToLong(&inteiro) ? Json(inteiro) : Json(codigo.utf8_string()) },
            { "caption", (texto.empty() ? codigo : com_codigo ? codigo + " " + texto : texto).utf8_string() } });
        entraram += (entraram.empty() ? "" : ", ") + codigo;
    }
    wxString detalhe;
    if (!entraram.empty()) {
        detalhe = L"opções que entraram: " + entraram;
    }
    if (!sairam.empty()) {
        detalhe += (detalhe.empty() ? "" : "; ") + wxString(L"opções que o schema não tem, e continuam: ") + sairam;
    }
    return detalhe;
}

static void CompletarCampos(Json& objeto, const wxString& pasta, const Json& catalogo,
    std::vector<ClassSchemaNFe::Diferenca>& mudancas)
{
    if (!objeto.contains("campos") || !objeto["campos"].is_object()) {
        return;
    }
    for (auto& item : objeto["campos"].items()) {
        Json& no = item.value();
        if (!no.is_object()) {
            continue;
        }
        const wxString nome = pasta + wxString::FromUTF8(item.key());
        const Json caminhos = !no.contains("nfe") ? Json::array() : no["nfe"].is_array() ? no["nfe"] : Json::array({ no["nfe"] });
        std::vector<const Json*> campos;
        for (const Json& caminho : caminhos) {
            const std::vector<const Json*> achados = NoCaminho(catalogo, Texto(caminho));
            if (achados.empty()) {
                mudancas.push_back({ L"Não existe", nome, L"o schema não tem " + Texto(caminho) });
            }
            campos.insert(campos.end(), achados.begin(), achados.end());
        }
        const std::string tipo = no.contains("tipo") && no["tipo"].is_string() ? no["tipo"].get<std::string>() : std::string();
        if (!campos.empty()) {
            wxString detalhe;
            const bool editavel = no.value("editavel", true); // o que o programa preenche nao tem o que limitar
            if (editavel && ((tipo == "texto" && !no.contains("mascara")) || tipo == "inteiro")) {
                detalhe = CompletarTamanhos(no, campos);
            }
            else if (tipo == "lista_fechada" && !no.contains("opcoes_tabela")) {
                detalhe = CompletarOpcoes(no, campos);
            }
            if (tipo != "sim_nao" && !no.contains("requerido_nfe") && editavel && SempreExigido(catalogo, campos)) {
                no["requerido_nfe"] = true;
                detalhe += (detalhe.empty() ? "" : "; ") + wxString(L"obrigatório na nota");
            }
            if (!detalhe.empty()) {
                mudancas.push_back({ "Mudou", nome, detalhe });
            }
        }
        CompletarCampos(no, nome + "/", catalogo, mudancas);
    }
}

std::vector<ClassSchemaNFe::Diferenca> ClassSchemaNFe::CompletarLayout(Json& estrutura, const Json& catalogo)
{
    std::vector<Diferenca> mudancas;
    try {
        CompletarCampos(estrutura, wxString(), catalogo, mudancas);
    }
    catch (const Json::exception&) {
        throw ERPException(L"O layout tem um campo que não dá para entender. Confira o arquivo.");
    }
    return mudancas;
}
