#include "ClassEstrutura.h"
#include "Util.h"
#include <wx/datetime.h>
#include <wx/filename.h>
#include <algorithm>
#include <map>
#include <regex>

using Json = ClassEstrutura::Json;
using Amostras = std::vector<const Json*>;

static const size_t MAXIMO_VALORES = 100;
static const size_t MAXIMO_FLAGS = 32;
static const size_t MAXIMO_OPCOES = 10000;

static Amostras Objetos(const Amostras& amostras)
{
    Amostras objetos;
    std::copy_if(amostras.begin(), amostras.end(), std::back_inserter(objetos), [](const Json* a) { return a->is_object(); });
    return objetos;
}

// Os itens de todas as listas, juntos.
static Amostras Itens(const Amostras& amostras)
{
    Amostras itens;
    for (const Json* amostra : amostras) {
        if (amostra->is_array()) {
            for (const Json& item : *amostra) {
                itens.push_back(&item);
            }
        }
    }
    return itens;
}

// Os valores do campo em cada objeto que o tem.
static Amostras Valores(const Amostras& objetos, const std::string& chave)
{
    Amostras valores;
    for (const Json* objeto : objetos) {
        const auto campo = objeto->find(chave);
        if (campo != objeto->end()) {
            valores.push_back(&*campo);
        }
    }
    return valores;
}

static Amostras SemObjetosNemNulos(const Amostras& amostras)
{
    Amostras outros;
    std::copy_if(amostras.begin(), amostras.end(), std::back_inserter(outros), [](const Json* a) { return !a->is_object() && !a->is_null(); });
    return outros;
}

// "data_nascimento" vira "Data nascimento".
static wxString CaptionDaChave(const std::string& chave)
{
    wxString texto = wxString::FromUTF8(chave);
    texto.Replace("_", " ");
    texto.Trim().Trim(false);
    return texto.empty() ? texto : texto.Left(1).Upper() + texto.Mid(1);
}

// So e inteiro quando todos os valores sao. Sem nenhum valor, fica decimal, que
// aceita os dois.
static std::string TipoDoNumero(const Amostras& amostras)
{
    static const std::regex inteiro(R"([+-]?\d+)");
    bool tem_valor = false;
    for (const Json* amostra : amostras) {
        if (amostra->is_null() || *amostra == "") {
            continue;
        }
        const bool texto_inteiro = amostra->is_string() && amostra->get_ref<const std::string&>().size() < 40 &&
            std::regex_match(amostra->get_ref<const std::string&>(), inteiro);
        if (!amostra->is_number_integer() && !texto_inteiro) {
            return "decimal";
        }
        tem_valor = true;
    }
    return tem_valor ? "inteiro" : "decimal";
}

static std::string SugerirTipo(const Amostras& amostras)
{
    if (std::any_of(amostras.begin(), amostras.end(), [](const Json* a) { return a->is_object(); })) {
        return "objeto";
    }
    if (std::any_of(amostras.begin(), amostras.end(), [](const Json* a) { return a->is_array(); })) {
        return "lista";
    }

    static const std::regex data(R"(\d{4}-\d{2}-\d{2}([T ].*)?|\d{2}/\d{2}/\d{4})");
    size_t total = 0, numeros = 0, flags = 0, datas = 0;
    for (const Json* amostra : amostras) {
        if (amostra->is_null() || *amostra == "") {
            continue;
        }
        total++;
        numeros += amostra->is_number();
        flags += amostra->is_boolean();
        datas += amostra->is_string() && amostra->get_ref<const std::string&>().size() < 40 &&
            std::regex_match(amostra->get_ref<const std::string&>(), data);
    }
    if (total > 0) {
        if (numeros == total) return TipoDoNumero(amostras);
        if (flags == total) return "sim_nao";
        if (datas == total) return "data";
    }
    return "texto";
}

// So sugere quando todos os valores tem numeros e sinais nas mesmas posicoes,
// como em "123.456.789-00".
static std::string SugerirMascara(const Amostras& amostras)
{
    std::string mascara;
    for (const Json* amostra : amostras) {
        if (amostra->is_null() || *amostra == "") {
            continue;
        }
        if (!amostra->is_string()) {
            return "";
        }
        std::string formato = amostra->get<std::string>();
        for (char& c : formato) {
            if (c >= '0' && c <= '9') {
                c = '9';
            }
            else if (std::string(".-/() ,:").find(c) == std::string::npos) {
                return "";
            }
        }
        if (!mascara.empty() && formato != mascara) {
            return "";
        }
        mascara = formato;
    }
    const bool tem_digito = mascara.find('9') != std::string::npos;
    const bool tem_sinal = mascara.find_first_not_of('9') != std::string::npos;
    return tem_digito && tem_sinal ? mascara : "";
}

wxString ClassEstrutura::Arquivo(const wxString& arquivo_dados)
{
    wxFileName nome(arquivo_dados);
    nome.SetName(nome.GetName() + ".struct");
    nome.SetExt("json");
    return nome.GetFullPath();
}

bool ClassEstrutura::EhArquivoEstrutura(const wxString& arquivo)
{
    return arquivo.Lower().EndsWith(".struct.json");
}

Json ClassEstrutura::Ler(const wxString& arquivo_dados)
{
    const wxString arquivo = Arquivo(arquivo_dados);
    return wxFileName::FileExists(arquivo) ? LerJson(arquivo) : Json();
}

// value() lanca Json::exception se o atributo existir com outro tipo.
static void ConferirAtributos(const Json& no)
{
    no.value("caption", "");
    no.value("mascara", "");
    no.value("caixa", "");
    no.value("hint", "");
    no.value("ajuda", "");
    no.value("rotulo", "");
    no.value("campo_padrao", "");
    no.value("posicao", "");
    no.value("lookup", "");
    no.value("mascaras", std::vector<std::string>());
    for (const char* atributo : { "editavel", "requerido", "unico", "chave_primaria", "auto_incremento", "oculto", "na_pesquisa", "na_tabela", "soma", "gravar_mascara" }) {
        no.value(atributo, true);
    }
    ClassEstrutura::LerOrdem(no);
    ClassEstrutura::LerAcumular(no);
    no.value("linhas", 0);
    no.value("largura", 0);
    no.value("herda", std::map<std::string, std::string>());
    if (no.contains("busca")) {
        const Json& busca = no["busca"];
        busca.at("tabela").get<std::string>();
        busca.at("coluna").get<std::string>();
        busca.at("preenche").get<std::map<std::string, std::string>>();
    }
    no.value("precisao", 0);
    no.value("tamanho_minimo", 0);
    no.value("tamanho_maximo", 0);
    for (const Json& opcao : no.value("opcoes", Json::array())) {
        opcao.value("valor", "");
        opcao.value("caption", "");
    }
    no.value("flags", std::vector<std::string>());
    no.value("banco", std::map<std::string, std::string>());
    no.value("opcoes_tabela", std::map<std::string, std::string>());
}

ClassEstrutura::ClassEstrutura(const Json& dados, const Json& gravada, const wxString& caption)
    : raiz(gravada)
{
    if (!dados.is_structured()) {
        throw ERPException(L"O JSON de dados precisa ser um objeto ou uma lista.");
    }
    try {
        if (raiz.is_null()) {
            raiz = { { "versao", 1 } };
        }
        if (raiz.value("versao", 0) != 1) {
            throw ERPException(L"A versão do arquivo de estrutura não é conhecida por este programa.");
        }
        // Primeiro completa tudo; so depois guarda os enderecos, que ja nao mudam.
        const Amostras amostras = { &dados };
        Completar(raiz, amostras, caption);
        Listar(raiz, amostras, L"(raiz)", wxEmptyString, -1, "");
        AcertarChaves();
    }
    catch (const Json::exception& e) {
        throw ERPException(wxString::Format(L"O arquivo de estrutura não está no formato esperado.\n\n%s",
            wxString::FromUTF8(e.what())));
    }
}

void ClassEstrutura::Completar(Json& no, const Amostras& amostras, const wxString& caption)
{
    if (!no.contains("caption")) {
        no["caption"] = caption.utf8_string();
    }

    // Nomes usados na primeira versao.
    if (no.value("tipo", "") == "opcoes") {
        no["tipo"] = "lista_fechada";
    }
    else if (no.value("tipo", "") == "flag") {
        no["tipo"] = "sim_nao";
    }
    else if (no.value("tipo", "") == "numero") {
        no["tipo"] = TipoDoNumero(amostras);
    }

    // Quem decide se e objeto, lista ou valor simples sao os dados.
    const auto estrutural = [](const std::string& tipo) { return tipo == "objeto" || tipo == "lista" ? tipo : std::string(); };
    const std::string sugerido = SugerirTipo(amostras);
    const std::string atual = no.value("tipo", "");
    const bool so_nulos = std::all_of(amostras.begin(), amostras.end(), [](const Json* a) { return a->is_null(); });
    if (atual.empty() || (!so_nulos && estrutural(atual) != estrutural(sugerido))) {
        no["tipo"] = sugerido;
        const std::string mascara = sugerido == "texto" ? SugerirMascara(amostras) : "";
        if (!mascara.empty() && !no.contains("mascara")) {
            no["editavel"] = no.value("editavel", true);
            no["mascara"] = mascara;
        }
    }

    const std::string tipo = no.value("tipo", "");
    if (tipo == "objeto") {
        CompletarCampos(no, Objetos(amostras));
    }
    else if (tipo == "lista") {
        const Amostras itens = Itens(amostras);
        const Amostras objetos = Objetos(itens);
        const Amostras outros = SemObjetosNemNulos(itens);
        if (!objetos.empty() || no.contains("campos")) {
            CompletarCampos(no, objetos);
        }
        if (!outros.empty() || no.contains("item")) {
            Completar(no["item"], outros, L"Item");
        }
    }
    else if (!no.contains("editavel")) {
        no["editavel"] = true;
    }
}

void ClassEstrutura::CompletarCampos(Json& no, const Amostras& objetos)
{
    if (!no.contains("campos")) {
        no["campos"] = Json::object();
    }
    Json& filhos = no["campos"];
    for (const Json* objeto : objetos) {
        for (const auto& campo : objeto->items()) {
            if (!filhos.contains(campo.key())) {
                filhos[campo.key()] = Json::object();
            }
        }
    }
    for (auto& filho : filhos.items()) {
        Completar(filho.value(), Valores(objetos, filho.key()), CaptionDaChave(filho.key()));
    }
}

void ClassEstrutura::Listar(Json& no, const Amostras& amostras, const wxString& caminho, const wxString& prefixo,
    int pai, const std::string& chave)
{
    ConferirAtributos(no);
    Campo campo;
    campo.caminho = caminho;
    campo.no = &no;
    campo.pai = pai;
    campo.chave = chave;
    campo.nos_dados = !amostras.empty();
    if (campo.Simples() && campo.Tipo() != "senha" && !campo.EhArquivo()) {
        for (const Json* amostra : amostras) {
            const wxString texto = TextoDoJson(*amostra);
            if (!texto.empty() && campo.valores.size() < MAXIMO_VALORES &&
                std::find(campo.valores.begin(), campo.valores.end(), texto) == campo.valores.end()) {
                campo.valores.push_back(texto);
            }
        }
        campo.exemplo = campo.valores.empty() ? wxString() : campo.valores.front();
    }
    const int indice = static_cast<int>(campos.size());
    campos.push_back(campo);

    const bool lista = campo.Tipo() == "lista";
    const Amostras itens = lista ? Itens(amostras) : amostras;
    const wxString inicio = lista ? prefixo + "[]" : prefixo;
    if (no.contains("campos")) {
        const Amostras objetos = Objetos(itens);
        for (auto& filho : no["campos"].items()) {
            const wxString nome = (inicio.empty() ? inicio : inicio + ".") + wxString::FromUTF8(filho.key());
            Listar(filho.value(), Valores(objetos, filho.key()), nome, nome, indice, filho.key());
        }
    }
    if (no.contains("item")) {
        Listar(no["item"], SemObjetosNemNulos(itens), inicio, inicio, indice, "valor");
    }
}

const Json& ClassEstrutura::Concluir(void)
{
    AcertarChaves();
    for (int i = 0; i < static_cast<int>(campos.size()); i++) {
        const Campo& campo = campos[i];
        const int minimo = campo.no->value("tamanho_minimo", 0);
        const int maximo = campo.no->value("tamanho_maximo", 0);
        if (maximo > 0 && minimo > maximo) {
            throw ERPException(wxString::Format(
                L"No campo \"%s\", o tamanho mínimo é maior que o máximo.", campo.caminho));
        }
        if (campo.Tipo() != "texto") {
            campo.no->erase("mascara");
            campo.no->erase("mascaras");
            campo.no->erase("gravar_mascara");
            campo.no->erase("caixa");
        }

        // A chave ja e requerida e unica; um sim/nao nunca fica vazio.
        const bool chave = campo.no->value("chave_primaria", false) && PodeSerChave(i);
        const bool regra = (campo.Simples() || Banco(i, "gravar") == "lookup") && !chave && campo.Tipo() != "sim_nao";
        const std::pair<const char*, bool> usos[] = { { "requerido", regra },
            { "unico", regra && campo.Simples() && campo.Tipo() != "senha" && !campo.EhArquivo() },
            { "chave_primaria", chave }, { "auto_incremento", chave && campo.Tipo() == "inteiro" } };
        for (const auto& [atributo, pode] : usos) {
            if (!pode || !campo.no->value(atributo, false)) {
                campo.no->erase(atributo);
            }
        }
        if (i > 0 && !EhCampoDeLookup(i)) {
            for (const char* atributo : { "lookup", "na_tabela" }) {
                campo.no->erase(atributo);
            }
        }
        if (campo.Tipo() != "decimal") {
            campo.no->erase("precisao");
        }
        else if (campo.no->value("precisao", 0) < 0 || campo.no->value("precisao", 0) > MAXIMO_PRECISAO) {
            throw ERPException(wxString::Format(L"No campo \"%s\", a precisão precisa ser de 1 a %d casas, ou vazia.",
                campo.caminho, static_cast<int>(MAXIMO_PRECISAO)));
        }
        if (!campo.TemOpcoes()) {
            campo.no->erase("opcoes");
            campo.no->erase("opcoes_tabela");
        }
        else if (!TabelaOpcoes(i, "tabela").empty()) {
            if (TabelaOpcoes(i, "valor").empty()) {
                throw ERPException(wxString::Format(L"Informe a coluna do valor nas opções do campo \"%s\".", campo.caminho));
            }
        }
        else {
            campo.no->erase("opcoes_tabela"); // a tabela foi apagada
            if (campo.no->value("opcoes", Json::array()).empty()) {
                throw ERPException(wxString::Format(L"Informe as opções do campo \"%s\".", campo.caminho));
            }
        }
        if (campo.Tipo() != "flags") {
            campo.no->erase("flags");
        }
        else {
            const size_t total = campo.no->value("flags", Json::array()).size();
            if (total == 0 || total > MAXIMO_FLAGS) {
                throw ERPException(wxString::Format(L"O campo \"%s\" precisa ter de 1 a %d flags, uma por linha.",
                    campo.caminho, static_cast<int>(MAXIMO_FLAGS)));
            }
        }
    }

    // Tira do mapeamento o que sobrou de uma escolha anterior.
    for (int i = 0; i < static_cast<int>(campos.size()); i++) {
        const std::vector<std::string> usados = AtributosBanco(i);
        for (const char* atributo : { "tabela", "chave", "ligacao", "coluna", "exibir" }) {
            if (std::find(usados.begin(), usados.end(), atributo) == usados.end()) {
                SetBanco(i, atributo, wxEmptyString);
            }
        }
        if (!PodeMapear(i)) {
            SetBanco(i, "gravar", wxEmptyString);
        }
    }
    return raiz;
}

void ClassEstrutura::SetTexto(int indice, const char* atributo, const wxString& valor)
{
    Json& no = *campos[indice].no;
    if (valor.empty()) {
        no.erase(atributo);
    }
    else {
        no[atributo] = valor.utf8_string();
    }
    size_t primeiro = 0;
    Religar(raiz, primeiro);
}

// Atributos que ficam juntos em um objeto do no, como "banco". O objeto so
// existe enquanto tiver algum.
static wxString LerGrupo(const Json& no, const char* grupo, const std::string& atributo)
{
    return no.contains(grupo) ? wxString::FromUTF8(no[grupo].value(atributo, "")) : wxString();
}

static void GravarGrupo(Json& no, const char* grupo, const std::string& atributo, const wxString& valor)
{
    if (!valor.empty()) {
        no[grupo][atributo] = valor.utf8_string();
    }
    else if (no.contains(grupo)) {
        no[grupo].erase(atributo);
        if (no[grupo].empty()) {
            no.erase(grupo);
        }
    }
}

// ---- Opcoes que vem de uma tabela

wxString ClassEstrutura::TabelaOpcoes(int indice, const std::string& atributo) const
{
    return LerGrupo(*campos[indice].no, "opcoes_tabela", atributo);
}

void ClassEstrutura::SetTabelaOpcoes(int indice, const std::string& atributo, const wxString& valor)
{
    GravarGrupo(*campos[indice].no, "opcoes_tabela", atributo, valor);
}

static Json LerOpcoesDoBanco(ClassDatabase& database, const wxString& sql)
{
    const DataSet dataset = database.Execute(sql);
    if (dataset.linhas.size() > MAXIMO_OPCOES) {
        throw ERPException(wxString::Format(L"A tabela tem mais de %d registros, e uma lista não comporta tantos.",
            static_cast<int>(MAXIMO_OPCOES)));
    }
    Json opcoes = Json::array();
    for (const auto& linha : dataset.linhas) {
        if (!linha[0].empty()) {
            opcoes.push_back({ { "valor", linha[0].utf8_string() },
                { "caption", (linha[1].empty() ? linha[0] : linha[1]).utf8_string() } });
            if (!linha[2].empty()) {
                opcoes.back()["excluido"] = true;
            }
            if (linha[3] == "0") {
                opcoes.back()["fora"] = true; // nao tem o bit
            }
        }
    }
    return opcoes;
}

void ClassEstrutura::CarregarOpcoes(ClassDatabase& database)
{
    std::map<wxString, Json> lidas; // a mesma tabela pode servir a varios campos
    wxString falhas;
    for (int i = 0; i < static_cast<int>(campos.size()); i++) {
        const wxString tabela = TabelaOpcoes(i, "tabela");
        if (!campos[i].TemOpcoes() || tabela.empty()) {
            continue;
        }
        Json& opcoes = (*campos[i].no)["opcoes"];
        opcoes = Json::array();
        const wxString valor = TabelaOpcoes(i, "valor");
        const wxString exibir = TabelaOpcoes(i, "exibir");
        const wxString flags = TabelaOpcoes(i, "flags");
        long bit = 0;
        if (!flags.empty() && (!TabelaOpcoes(i, "bit").ToLong(&bit) || bit < 1 || bit > 32)) {
            throw ERPException(wxString::Format(L"%s: o \"bit\" de \"opcoes_tabela\" precisa ser de 1 a 32.", campos[i].caminho));
        }
        const wxString marcado = flags.empty() ? wxString("1") :
            wxString::Format("(COALESCE(%s, 0) & %lld) <> 0", database.EscaparNome(flags), 1LL << (bit - 1));
        const wxString sql = wxString::Format("SELECT %s, %s, %s, %s FROM %s ORDER BY 2, 1 LIMIT %d", database.EscaparNome(valor),
            database.EscaparNome(exibir.empty() ? valor : exibir),
            database.TemColuna(tabela, "u_delete") ? "u_delete" : "NULL", marcado, database.EscaparNome(tabela),
            static_cast<int>(MAXIMO_OPCOES) + 1);
        try {
            if (lidas.find(sql) == lidas.end()) {
                lidas[sql] = LerOpcoesDoBanco(database, sql);
            }
            opcoes = lidas[sql];
        }
        catch (const ERPException& e) {
            falhas += wxString::Format("\n\n%s: %s", campos[i].caminho, e.Mensagem());
        }
    }
    if (!falhas.empty()) {
        throw ERPException(L"Não foi possível ler as opções destes campos:" + falhas);
    }
}

// ---- Chave primaria

int ClassEstrutura::CampoChave(int dono) const
{
    for (int i = 1; i < static_cast<int>(campos.size()); i++) {
        if (campos[i].no->value("chave_primaria", false) && PodeSerChave(i) && DonoDaTabela(i) == dono) {
            return i;
        }
    }
    return -1;
}

bool ClassEstrutura::PodeSerChave(int indice) const
{
    const int dono = DonoDaTabela(indice);
    return campos[indice].Simples() && PodeMapear(indice) && (dono == 0 || (dono > 0 && campos[dono].Tipo() == "lista"));
}

void ClassEstrutura::SetChave(int indice, bool chave)
{
    const int anterior = CampoChave(DonoDaTabela(indice));
    for (int i : { anterior, indice }) {
        if (i >= 0) {
            campos[i].no->erase("chave_primaria");
            campos[i].no->erase("auto_incremento");
        }
    }
    if (chave) {
        (*campos[indice].no)["chave_primaria"] = true;
        if (campos[indice].Tipo() == "inteiro") {
            (*campos[indice].no)["auto_incremento"] = true;
        }
    }
}

// Tabela ainda sem a chave marcada: usa o campo da coluna que estava em "chave",
// como era antes, ou o "id". Depois disso, "chave" sobra na tabela sem campo para ela.
void ClassEstrutura::AcertarChaves(void)
{
    for (int dono = 0; dono < static_cast<int>(campos.size()); dono++) {
        if (dono > 0 && (campos[dono].Tipo() != "lista" || Banco(dono, "gravar") != "tabela")) {
            continue;
        }
        const wxString coluna = Banco(dono, "chave");
        for (int i = 1; i < static_cast<int>(campos.size()) && CampoChave(dono) < 0; i++) {
            if (!PodeSerChave(i) || DonoDaTabela(i) != dono) {
                continue;
            }
            const bool da_coluna = !coluna.empty() && Banco(i, "coluna").IsSameAs(coluna, false);
            const bool eh_id = coluna.empty() && campos[i].pai == dono && campos[i].Tipo() == "inteiro" &&
                wxString::FromUTF8(campos[i].chave).IsSameAs("id", false);
            if (da_coluna || eh_id) {
                SetChave(i, true);
            }
        }
        if (dono == 0 || CampoChave(dono) >= 0) {
            SetBanco(dono, "chave", wxEmptyString);
        }
    }
}

// ---- Campos de um lookup

bool ClassEstrutura::EhChaveDoLookup(const Json& no_lookup, const Json& no_campo)
{
    const wxString chave = LerGrupo(no_lookup, "banco", "chave");
    // Com "tabela", o campo mostra o que esta em uma terceira tabela, mesmo se a coluna for a da chave.
    return !chave.empty() && LerGrupo(no_campo, "banco", "tabela").empty() &&
        LerGrupo(no_campo, "banco", "coluna").IsSameAs(chave, false);
}

std::string ClassEstrutura::UsoNoLookup(const Json& no_lookup, const std::string& campo)
{
    const Json irmaos = no_lookup.value("campos", Json::object());
    if (std::any_of(irmaos.begin(), irmaos.end(), [](const Json& irmao) { return irmao.contains("lookup"); })) {
        return irmaos.at(campo).value("lookup", "");
    }
    bool tem_pesquisa = false;
    for (const auto& irmao : irmaos.items()) {
        const bool aparece = !irmao.value().value("oculto", false);
        const std::string uso = !aparece ? "" : EhChaveDoLookup(no_lookup, irmao.value()) ? "chave" :
            tem_pesquisa ? "leitura" : "pesquisa";
        if (irmao.key() == campo) {
            return uso;
        }
        tem_pesquisa = tem_pesquisa || uso == "pesquisa";
    }
    return std::string();
}

bool ClassEstrutura::EhCampoDeLookup(int indice) const
{
    const int pai = campos[indice].pai;
    return pai > 0 && campos[indice].Simples() && campos[pai].Tipo() == "objeto" && Banco(pai, "gravar") == "lookup";
}

std::string ClassEstrutura::UsoNoLookup(int indice) const
{
    return EhCampoDeLookup(indice) ? UsoNoLookup(*campos[campos[indice].pai].no, campos[indice].chave) : std::string();
}

void ClassEstrutura::SetUsoNoLookup(int indice, const std::string& uso)
{
    // O primeiro que for escolhido tira o que valia para os outros: grava todos.
    std::vector<std::pair<Json*, std::string>> usos;
    for (int i = 0; i < static_cast<int>(campos.size()); i++) {
        if (campos[i].pai == campos[indice].pai && EhCampoDeLookup(i)) {
            usos.push_back({ campos[i].no, i == indice ? uso : UsoNoLookup(i) });
        }
    }
    for (const auto& [no, valor] : usos) {
        if (valor.empty()) {
            no->erase("lookup");
        }
        else {
            (*no)["lookup"] = valor;
        }
    }
}

bool ClassEstrutura::PodeMover(int indice, int passo) const
{
    const int vizinho = indice + passo;
    return vizinho > 0 && vizinho < static_cast<int>(campos.size()) && campos[vizinho].pai == campos[indice].pai &&
        EhCampoDeLookup(indice) && EhCampoDeLookup(vizinho);
}

void ClassEstrutura::Mover(int indice, int passo)
{
    Json& filhos = (*campos[campos[indice].pai].no)["campos"];
    std::vector<std::pair<std::string, Json>> ordem;
    for (const auto& filho : filhos.items()) {
        ordem.push_back({ filho.key(), filho.value() });
    }
    const auto posicao = std::find_if(ordem.begin(), ordem.end(), [&](const auto& filho) { return filho.first == campos[indice].chave; });
    std::iter_swap(posicao, posicao + passo);
    Json novos = Json::object();
    for (const auto& [nome, no] : ordem) {
        novos[nome] = no;
    }
    filhos = novos;
    std::swap(campos[indice], campos[indice + passo]);
    size_t primeiro = 0;
    Religar(raiz, primeiro);
}

// ---- Mapeamento com o banco

wxString ClassEstrutura::Banco(int indice, const std::string& atributo) const
{
    return LerGrupo(*campos[indice].no, "banco", atributo);
}

void ClassEstrutura::SetBanco(int indice, const std::string& atributo, const wxString& valor)
{
    GravarGrupo(*campos[indice].no, "banco", atributo, valor);
    size_t primeiro = 0;
    Religar(raiz, primeiro);
}

void ClassEstrutura::Religar(Json& no, size_t& indice)
{
    campos[indice++].no = &no;
    if (no.contains("campos")) {
        for (auto& filho : no["campos"].items()) {
            Religar(filho.value(), indice);
        }
    }
    if (no.contains("item")) {
        Religar(no["item"], indice);
    }
}

bool ClassEstrutura::PodeMapear(int indice) const
{
    for (int pai = campos[indice].pai; pai > 0; pai = campos[pai].pai) {
        const wxString gravar = Banco(pai, "gravar");
        if (gravar == "blob" || (campos[pai].Tipo() == "lista" && gravar != "tabela")) {
            return false;
        }
    }
    return true;
}

std::vector<std::string> ClassEstrutura::AtributosBanco(int indice) const
{
    if (indice == 0) {
        return { "tabela" };
    }
    if (!PodeMapear(indice)) {
        return {};
    }
    const wxString gravar = Banco(indice, "gravar");
    if (campos[indice].Simples() && Banco(campos[indice].pai, "gravar") == "lookup" && !Banco(indice, "tabela").empty()) {
        return { "coluna", "tabela", "chave", "exibir" }; // vem de uma terceira tabela
    }
    if (campos[indice].Simples() || gravar == "blob") {
        return { "coluna" };
    }
    if (campos[indice].Tipo() == "lista") {
        if (gravar != "tabela") {
            return {};
        }
        return CampoChave(indice) >= 0 ? std::vector<std::string>{ "tabela", "ligacao" } :
            std::vector<std::string>{ "tabela", "chave", "ligacao" };
    }
    return gravar == "lookup" ? std::vector<std::string>{ "coluna", "tabela", "chave", "exibir" } : std::vector<std::string>();
}

bool ClassEstrutura::EhPadrao(const Json& item, const std::string& campo)
{
    const Json valor = item.value(campo, Json());
    return valor == true || valor == 1 || valor == "1" || valor == "S";
}

void ClassEstrutura::AcertarPadrao(Json& lista, const std::string& campo, int preferido)
{
    if (campo.empty() || lista.empty()) {
        return;
    }
    int padrao = preferido;
    for (int i = 0; i < static_cast<int>(lista.size()) && padrao < 0; i++) {
        if (EhPadrao(lista[i], campo)) {
            padrao = i;
        }
    }
    padrao = std::max(padrao, 0);
    for (int i = 0; i < static_cast<int>(lista.size()); i++) {
        if (EhPadrao(lista[i], campo) != (i == padrao) || !lista[i].contains(campo)) {
            lista[i][campo] = i == padrao;
        }
    }
}

std::vector<ClassEstrutura::Ordem> ClassEstrutura::LerOrdem(const Json& no)
{
    std::vector<Ordem> ordem;
    if (!no.is_object()) {
        return ordem; // um JSON sem estrutura
    }
    try {
        for (const Json& item : no.value("ordem", Json::array())) {
            ordem.push_back({ item.at("campo").get<std::string>(), item.value("decrescente", false) });
        }
    }
    catch (const Json::exception&) {
        throw ERPException(wxString::Format(L"%s: o atributo \"ordem\" precisa ser uma lista de \"campo\" e \"decrescente\".",
            wxString::FromUTF8(no.value("caption", ""))));
    }
    return ordem;
}

std::vector<ClassEstrutura::Acumular> ClassEstrutura::LerAcumular(const Json& no)
{
    std::vector<Acumular> acumular;
    if (!no.is_object()) {
        return acumular;
    }
    try {
        for (const Json& item : no.value("acumular", Json::array())) {
            acumular.push_back({ item.at("campo").get<std::string>(), wxString::FromUTF8(item.value("caption", "Acumulado")),
                item.value("decrescente", false) });
        }
    }
    catch (const Json::exception&) {
        throw ERPException(wxString::Format(L"%s: o atributo \"acumular\" precisa ser uma lista de \"campo\", \"caption\" e \"decrescente\".",
            wxString::FromUTF8(no.value("caption", ""))));
    }
    return acumular;
}

void ClassEstrutura::PorValoresIniciais(const Json& no, Json& registro)
{
    const auto campos = no.find("campos");
    if (campos == no.end() || !registro.is_object()) {
        return;
    }
    for (const auto& campo : campos->items()) {
        const Json& no_campo = campo.value();
        const std::string tipo = no_campo.value("tipo", "");
        if (tipo == "objeto" && registro.contains(campo.key())) {
            PorValoresIniciais(no_campo, registro[campo.key()]);
        }
        else if (no_campo.contains("valor_inicial")) {
            const Json& valor = no_campo["valor_inicial"];
            registro[campo.key()] = tipo == "data" && valor == "hoje" ? Json(wxDateTime::Today().FormatISODate().utf8_string()) : valor;
        }
    }
}

int ClassEstrutura::DonoDaTabela(int indice) const
{
    int pai = campos[indice].pai;
    while (pai > 0 && campos[pai].Tipo() == "objeto" && Banco(pai, "gravar") != "lookup") {
        pai = campos[pai].pai;
    }
    return pai;
}

wxString ClassEstrutura::TabelaDoCampo(int indice) const
{
    const int dono = DonoDaTabela(indice);
    return dono < 0 || !PodeMapear(indice) ? wxString() : Banco(dono, "tabela");
}

static bool TemColuna(const std::vector<std::string>& atributos)
{
    return std::find(atributos.begin(), atributos.end(), "coluna") != atributos.end();
}

int ClassEstrutura::PreencherColunas(const std::vector<TabelaInfo>& tabelas)
{
    const int total = static_cast<int>(campos.size());
    std::map<std::pair<int, wxString>, bool> usadas;
    for (int i = 0; i < total; i++) {
        usadas[{ DonoDaTabela(i), Banco(i, "coluna").Lower() }] = true;
    }

    int preenchidas = 0;
    for (int i = 1; i < total; i++) {
        const wxString tabela = TabelaDoCampo(i);
        if (tabela.empty() || !TemColuna(AtributosBanco(i)) || !Banco(i, "coluna").empty()) {
            continue;
        }

        // "rua", dentro de "endereco", pode ser "endereco_rua" ou "rua".
        const wxString nome = wxString::FromUTF8(campos[i].chave);
        const int dono = DonoDaTabela(i);
        wxString completo = nome;
        for (int pai = campos[i].pai; pai != dono; pai = campos[pai].pai) {
            completo = wxString::FromUTF8(campos[pai].chave) + "_" + completo;
        }
        std::vector<wxString> nomes = { completo, nome };
        if (Banco(i, "gravar") == "lookup") {
            nomes.insert(nomes.begin(), { completo + "_id", nome + "_id", "id_" + nome });
        }

        const auto info = std::find_if(tabelas.begin(), tabelas.end(),
            [&](const TabelaInfo& t) { return t.nome.IsSameAs(tabela, false); });
        for (const wxString& opcao : nomes) {
            wxString coluna = opcao;
            if (info != tabelas.end()) {
                const auto existente = std::find_if(info->campos.begin(), info->campos.end(),
                    [&](const TabelaInfo::Campo& c) { return c.nome.IsSameAs(opcao, false); });
                coluna = existente == info->campos.end() ? wxString() : existente->nome;
            }
            bool& usada = usadas[{ dono, coluna.Lower() }];
            if (!coluna.empty() && !usada) {
                usada = true;
                SetBanco(i, "coluna", coluna);
                preenchidas++;
                break;
            }
        }
    }
    return preenchidas;
}

wxArrayString ClassEstrutura::PendenciasBanco(void) const
{
    wxArrayString pendencias;
    if (std::none_of(campos.begin(), campos.end(), [](const Campo& c) { return c.no->contains("banco"); })) {
        return pendencias;
    }

    static const std::map<std::string, wxString> NOMES = { { "tabela", L"a tabela" }, { "chave", L"a chave" },
        { "ligacao", L"a ligação" }, { "coluna", L"a coluna" }, { "exibir", L"o campo a exibir" } };
    std::map<std::pair<int, wxString>, wxString> colunas;
    for (int i = 0; i < static_cast<int>(campos.size()); i++) {
        const std::vector<std::string> atributos = AtributosBanco(i);
        // Campo simples sem coluna nao e gravado, e isso pode ser de proposito.
        if (i == 0 || !campos[i].Simples() || atributos.size() > 1) {
            for (const std::string& atributo : atributos) {
                if (Banco(i, atributo).empty()) {
                    pendencias.Add(wxString::Format(L"%s: falta %s", campos[i].caminho, NOMES.at(atributo)));
                }
            }
        }
        if (i == 0 && CampoChave(0) < 0) {
            pendencias.Add(wxString::Format(L"%s: falta a chave primária. Marque a opção Chave em um campo.", campos[i].caminho));
        }
        const wxString coluna = TemColuna(atributos) ? Banco(i, "coluna") : wxString();
        for (int pai = campos[i].pai; campos[i].Tipo() == "senha" && pai > 0; pai = campos[pai].pai) {
            if (Banco(pai, "gravar") == "blob") {
                pendencias.Add(wxString::Format(L"%s: uma senha não pode ficar dentro de um blob, porque seria gravada sem hash",
                    campos[i].caminho));
            }
        }
        if (campos[i].Simples() && PodeMapear(i) && coluna.empty()) {
            const bool chave = campos[i].no->value("chave_primaria", false);
            if (chave || campos[i].no->value("unico", false)) {
                pendencias.Add(wxString::Format(chave ? L"%s: é a chave primária e falta a coluna" :
                    L"%s: é único e falta a coluna", campos[i].caminho));
            }
        }
        // O campo de leitura que vem de uma terceira tabela so usa a coluna para chegar nela.
        const bool terceira = campos[i].Simples() && !Banco(i, "tabela").empty();
        if (!coluna.empty() && !terceira) {
            const auto [outro, nova] = colunas.insert({ { DonoDaTabela(i), coluna.Lower() }, campos[i].caminho });
            if (!nova) {
                pendencias.Add(wxString::Format(L"%s: usa a mesma coluna de %s (%s)", campos[i].caminho, outro->second, coluna));
            }
        }
    }
    return pendencias;
}
