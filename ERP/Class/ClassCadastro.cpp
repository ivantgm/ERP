#include "ClassCadastro.h"
#include "ArquivoBanco.h"
#include "ClassMascara.h"
#include "ClassUsuario.h"
#include "DateTextCtrl.h"
#include "Util.h"
#include <wx/datetime.h>
#include <wx/dir.h>
#include <wx/tokenzr.h>
#include <algorithm>
#include <map>

using Json = ClassCadastro::Json;

static bool Blob(const std::string& tipo)
{
    return tipo == "objeto" || tipo == "lista";
}

static bool Numerico(const std::string& tipo)
{
    return tipo == "inteiro" || tipo == "decimal" || tipo == "flags";
}

// Troca os valores de exemplo por valores vazios do mesmo tipo.
static Json Esvaziar(const Json& valor)
{
    if (valor.is_object()) {
        Json objeto = Json::object();
        for (const auto& campo : valor.items()) {
            objeto[campo.key()] = Esvaziar(campo.value());
        }
        return objeto;
    }
    if (valor.is_array()) {
        return Json::array();
    }
    return valor.is_string() ? Json("") : valor.is_boolean() ? Json(false) : Json();
}

// O objeto de um blob com todos os campos do modelo: os que entraram no layout depois de ele ser
// gravado ficam vazios, e os que sairam continuam la.
static Json Completar(const Json& modelo, const Json& gravado)
{
    Json completo = Esvaziar(modelo);
    for (const auto& campo : gravado.items()) {
        const auto no_modelo = modelo.find(campo.key());
        completo[campo.key()] = no_modelo != modelo.end() && no_modelo->is_object() && campo.value().is_object() ?
            Completar(*no_modelo, campo.value()) : campo.value();
    }
    return completo;
}

ClassCadastro::ClassCadastro(const wxString& layout, ClassDatabase& database)
    : database(database), layout(layout)
{
    const wxString arquivo = Arquivo(layout);
    exemplo = LerJson(arquivo);
    Json gravada = ClassEstrutura::Ler(arquivo);
    if (!exemplo.is_object() || gravada.is_null()) {
        throw ERPException(wxString::Format(L"O layout \"%s\" precisa ser um objeto e ter o arquivo \"%s\".",
            arquivo, ClassEstrutura::Arquivo(arquivo)));
    }
    if (gravada.contains("herda")) {
        gravada = Herdar(gravada);
    }
    estrutura = std::make_unique<ClassEstrutura>(exemplo, gravada, layout);
    vazio = Esvaziar(exemplo);
    try {
        LerColunas();
        LerColunasPesquisa();
        LerOrdemFixa();
    }
    catch (const ERPException& e) {
        throw ERPException(wxString::Format(L"O mapeamento do layout \"%s\" com o banco não está completo.\n\n%s",
            layout, e.Mensagem()));
    }
    ConferirControle(principal);
    if (derivada) {
        ConferirControle(*derivada);
    }
    for (const Tabela& lista : listas) {
        ConferirControle(lista);
    }
    estrutura->CarregarOpcoes(database);
}

wxString ClassCadastro::Arquivo(const wxString& layout)
{
    return PastaPrograma() + wxFILE_SEP_PATH + "layouts" + wxFILE_SEP_PATH + layout + ".json";
}

Json ClassCadastro::Herdar(Json gravada)
{
    try {
        const Json herda = gravada.at("herda");
        const wxString origem = wxString::FromUTF8(herda.at("layout").get<std::string>());
        Json base = ClassEstrutura::Ler(Arquivo(origem));
        if (base.is_null() || base.contains("herda")) {
            throw ERPException(wxString::Format(
                L"O layout \"%s\" herda de \"%s\", que precisa ter uma estrutura e não herdar de outro.", layout, origem));
        }
        const std::string tabela = gravada.at("banco").at("tabela").get<std::string>();
        Tabela propria;
        propria.nome = wxString::FromUTF8(tabela);
        propria.ligacao = wxString::FromUTF8(herda.at("coluna").get<std::string>());
        derivada = propria;
        titulo_origem = wxString::FromUTF8(base.value("caption", ""));

        Json campos = base.at("campos");
        Json valores = LerJson(Arquivo(origem));
        for (const auto& campo : gravada.at("campos").items()) {
            if (campos.contains(campo.key()) || valores.contains(campo.key())) {
                throw ERPException(wxString::Format(L"O campo \"%s\" do layout \"%s\" já existe em \"%s\", de onde ele herda.",
                    wxString::FromUTF8(campo.key()), layout, origem));
            }
            campos[campo.key()] = campo.value();
            campos[campo.key()]["origem"] = tabela; // so na memoria
            valores[campo.key()] = exemplo.at(campo.key());
        }
        exemplo = valores;
        gravada["campos"] = campos;
        gravada["banco"] = base.at("banco");
        if (base.contains("ordem") && !gravada.contains("ordem")) {
            gravada["ordem"] = base["ordem"];
        }
        return gravada;
    }
    catch (const Json::exception&) {
        throw ERPException(wxString::Format(
            L"O layout \"%s\" herda de outro, e falta \"layout\", \"coluna\", a tabela, os campos ou os exemplos deles.", layout));
    }
}

bool ClassCadastro::Proprio(int indice) const
{
    const auto& campos = estrutura->Campos();
    while (campos[indice].pai > 0) {
        indice = campos[indice].pai;
    }
    return derivada && campos[indice].no->contains("origem");
}

std::vector<Json::json_pointer> ClassCadastro::CamposProprios(void) const
{
    std::vector<Json::json_pointer> campos;
    for (size_t i = 1; derivada && i < derivada->colunas.size(); i++) {
        campos.push_back(derivada->colunas[i].campo);
    }
    return campos;
}

std::vector<Json::json_pointer> ClassCadastro::ListasProprias(void) const
{
    std::vector<Json::json_pointer> caminhos;
    for (const Tabela& lista : listas) {
        if (lista.propria) {
            caminhos.push_back(lista.lista);
        }
    }
    return caminhos;
}

Json ClassCadastro::Novo(void) const
{
    Json registro = vazio;
    ClassEstrutura::PorValoresIniciais(Estrutura(), registro);
    return registro;
}

Json ClassCadastro::NovoItem(const Json::json_pointer& lista) const
{
    for (const Tabela& tabela : listas) {
        if (tabela.lista == lista) {
            return tabela.vazio;
        }
    }
    throw ERPException(wxString::Format(L"O layout \"%s\" não tem a lista \"%s\".", layout, wxString::FromUTF8(lista.to_string())));
}

void ClassCadastro::ConferirControle(const Tabela& tabela) const
{
    for (const char* campo : { "u_delete", "ts_delete", "u_edit", "ts_edit", "u_insert", "ts_insert" }) {
        if (!database.TemColuna(tabela.nome, campo)) {
            throw ERPException(wxString::Format(L"A tabela \"%s\" não existe ou não tem o campo \"%s\".\n\n"
                L"Toda tabela precisa dos campos u_insert, ts_insert, u_edit, ts_edit, u_delete e ts_delete.", tabela.nome, campo));
        }
    }
}

void ClassCadastro::LerColunas(void)
{
    const wxArrayString pendencias = estrutura->PendenciasBanco();
    if (!pendencias.empty()) {
        throw ERPException(wxJoin(pendencias, '\n', 0));
    }
    const auto& campos = estrutura->Campos();
    const int chave_principal = estrutura->CampoChave(0);
    principal.nome = estrutura->Banco(0, "tabela");
    principal.vazio = vazio;
    if (principal.nome.empty()) {
        throw ERPException(L"Falta a tabela.");
    }
    if (chave_principal < 0) {
        throw ERPException(L"Falta a chave primária.");
    }
    principal.auto_incremento = campos[chave_principal].no->value("auto_incremento", false);

    std::map<int, size_t> posicoes; // do campo da lista em "listas"
    for (int i = 1; i < static_cast<int>(campos.size()); i++) {
        const int dono = estrutura->DonoDaTabela(i);
        if (!estrutura->PodeMapear(i) || (dono > 0 && campos[dono].Tipo() == "objeto")) {
            continue; // vai em um blob, nao e gravado ou e de um lookup
        }
        const wxString gravar = estrutura->Banco(i, "gravar");
        if (gravar == "tabela") {
            if (dono != 0) {
                throw ERPException(wxString::Format(L"%s: uma lista dentro de outra ainda não está pronta.", campos[i].caminho));
            }
            posicoes[i] = listas.size();
            listas.push_back(CriarLista(i));
            continue;
        }
        if (estrutura->Banco(i, "coluna").empty()) {
            continue;
        }
        Tabela& tabela = dono != 0 ? listas[posicoes.at(dono)] : Proprio(i) ? *derivada : principal;
        const Json& valores = dono == 0 ? exemplo : exemplo.at(tabela.lista)[0];
        const Json::json_pointer caminho = Caminho(i, dono);
        const Coluna coluna = CriarColuna(*campos[i].no, caminho,
            valores.contains(caminho) ? valores.at(caminho) : Json());
        if (coluna.unico && dono != 0) {
            throw ERPException(wxString::Format(L"%s: único em uma lista ainda não está pronto.", campos[i].caminho));
        }
        tabela.colunas.insert(i == estrutura->CampoChave(dono) ? tabela.colunas.begin() : tabela.colunas.end(), coluna);
    }
    if (derivada) { // a linha dela e achada pela chave da origem, e o id dela nao e usado
        Coluna chave = principal.colunas[0];
        chave.nome = derivada->ligacao;
        derivada->colunas.insert(derivada->colunas.begin(), chave);
        derivada->vazio = vazio;
    }
}

Json::json_pointer ClassCadastro::Caminho(int indice, int dono) const
{
    const auto& campos = estrutura->Campos();
    std::vector<std::string> chaves;
    for (int i = indice; i > dono; i = campos[i].pai) {
        chaves.insert(chaves.begin(), campos[i].chave);
    }
    Json::json_pointer caminho;
    for (const std::string& chave : chaves) {
        caminho.push_back(chave);
    }
    return caminho;
}

ClassCadastro::Tabela ClassCadastro::CriarLista(int indice) const
{
    const auto& campo = estrutura->Campos()[indice];
    Tabela tabela;
    tabela.nome = estrutura->Banco(indice, "tabela");
    tabela.ligacao = estrutura->Banco(indice, "ligacao");
    tabela.lista = Caminho(indice, 0);
    tabela.padrao = campo.no->value("campo_padrao", "");
    const int chave = estrutura->CampoChave(indice);
    if (chave < 0 || !estrutura->Campos()[chave].no->value("auto_incremento", false)) {
        throw ERPException(wxString::Format(L"%s: a lista precisa de um campo que seja a chave primária, com auto incremento.",
            campo.caminho));
    }
    tabela.auto_incremento = true;
    const Json& itens = exemplo.at(tabela.lista);
    if (itens.empty() || !itens[0].is_object()) {
        throw ERPException(wxString::Format(L"%s: a lista precisa ter um item de exemplo.", campo.caminho));
    }
    tabela.vazio = Esvaziar(itens[0]);
    tabela.propria = Proprio(indice);
    for (const ClassEstrutura::Ordem& ordem : ClassEstrutura::LerOrdem(*campo.no)) {
        if (!campo.no->at("campos").contains(ordem.campo)) {
            throw ERPException(wxString::Format(L"%s: o campo \"%s\", da ordem, não existe na lista.",
                campo.caminho, wxString::FromUTF8(ordem.campo)));
        }
    }
    for (const ClassEstrutura::Acumular& acumular : ClassEstrutura::LerAcumular(*campo.no)) {
        const Json no = campo.no->at("campos").value(acumular.campo, Json::object());
        const std::string tipo = no.value("tipo", "");
        if ((tipo != "inteiro" && tipo != "decimal") || no.value("oculto", false)) {
            throw ERPException(wxString::Format(L"%s: o campo \"%s\", de acumular, precisa ser um número que aparece na lista.",
                campo.caminho, wxString::FromUTF8(acumular.campo)));
        }
    }
    return tabela;
}

ClassCadastro::Coluna ClassCadastro::CriarColuna(const Json& no, const Json::json_pointer& campo, const Json& modelo)
{
    const Json& banco = no.at("banco");
    const bool lookup = banco.value("gravar", "") == "lookup";
    return { campo, wxString::FromUTF8(banco.value("coluna", "")), wxString::FromUTF8(no.value("caption", "")),
        lookup ? std::string("lookup") : no.value("tipo", ""), no.value("requerido", false), no.value("unico", false),
        &no, modelo, lookup ? CriarLookup(no) : nullptr };
}

std::shared_ptr<const ClassCadastro::Lookup> ClassCadastro::CriarLookup(const Json& no)
{
    const Json& banco = no.at("banco");
    auto lookup = std::make_shared<Lookup>();
    lookup->tabela = wxString::FromUTF8(banco.value("tabela", ""));
    lookup->chave = wxString::FromUTF8(banco.value("chave", ""));
    bool tem_chave = false;
    for (const auto& campo : no.at("campos").items()) {
        if (campo.value().contains("banco") && campo.value()["banco"].contains("coluna")) {
            Json::json_pointer caminho;
            caminho.push_back(campo.key());
            const std::string uso = campo.value().value("lookup", "leitura");
            if (uso != "chave" && uso != "pesquisa" && uso != "leitura") {
                throw ERPException(wxString::Format(L"%s: o atributo \"lookup\" só pode ser chave, pesquisa ou leitura, e não \"%s\".",
                    wxString::FromUTF8(campo.value().value("caption", campo.key())), wxString::FromUTF8(uso)));
            }
            const bool de_outra = campo.value()["banco"].contains("tabela");
            if (uso == "chave" && de_outra) {
                throw ERPException(wxString::Format(L"%s: um campo que vem de outra tabela não pode ser chave.",
                    wxString::FromUTF8(campo.value().value("caption", campo.key()))));
            }
            lookup->colunas.push_back(CriarColuna(campo.value(), caminho, Json()));
            if (!de_outra && lookup->colunas.back().nome.IsSameAs(lookup->chave, false)) {
                lookup->campo_chave = caminho;
                tem_chave = true;
            }
        }
    }
    if (!tem_chave) {
        throw ERPException(wxString::Format(L"%s: falta um campo com a coluna \"%s\", a chave da tabela \"%s\".",
            wxString::FromUTF8(no.value("caption", "")), lookup->chave, lookup->tabela));
    }
    return lookup;
}

// As consultas usam p para a tabela do cadastro, d para a derivada dela, i para o item da lista e l para o lookup.
void ClassCadastro::LerColunasPesquisa(void)
{
    const auto nome = [this](const wxString& coluna) { return database.EscaparNome(coluna); };
    const auto adicionar = [this](Coluna coluna, const wxString& prefixo, const wxString& sql) {
        coluna.nome = prefixo + coluna.nome;
        pesquisa.push_back({ coluna, sql });
    };
    const auto na_pesquisa = [](const Coluna& coluna) { return coluna.no->value("na_pesquisa", false); };
    // Colunas do lookup que esta em "coluna", que e da tabela com este apelido.
    const auto do_lookup = [&](const Coluna& coluna, const wxString& apelido, const wxString& prefixo,
        const wxString& origem, const wxString& condicao) {
        for (const Coluna& campo : coluna.lookup->colunas) {
            if (na_pesquisa(campo)) {
                adicionar(campo, prefixo + coluna.nome + "_", "(SELECT " + SqlDoLookup(campo, "l") + " FROM " + origem +
                    nome(coluna.lookup->tabela) + " l WHERE l." + nome(coluna.lookup->chave) + " = " + apelido + "." +
                    nome(coluna.nome) + condicao + ")");
            }
        }
    };

    const auto da_tabela = [&](const Tabela& tabela, const wxString& apelido, size_t primeira) {
        for (size_t i = primeira; i < tabela.colunas.size(); i++) {
            const Coluna& coluna = tabela.colunas[i];
            if (coluna.lookup) {
                do_lookup(coluna, apelido, wxEmptyString, wxEmptyString, wxEmptyString);
            }
            else if (!Blob(coluna.tipo) && coluna.tipo != "senha" && coluna.tipo != "arquivo" && coluna.tipo != "imagem" && coluna.no->value("na_pesquisa", true)) {
                adicionar(coluna, wxEmptyString, apelido + "." + nome(coluna.nome));
            }
        }
    };
    da_tabela(principal, "p", 0);
    if (derivada) {
        da_tabela(*derivada, "d", 1);
    }
    for (const Tabela& lista : listas) {
        const auto padrao = std::find_if(lista.colunas.begin(), lista.colunas.end(),
            [&](const Coluna& coluna) { return coluna.campo == Json::json_pointer("/" + lista.padrao); });
        if (padrao == lista.colunas.end()) {
            continue;
        }
        const wxString condicao = "i." + nome(lista.ligacao) + " = p." + nome(principal.colunas[0].nome) +
            " AND i.u_delete IS NULL AND i." + nome(padrao->nome) + " = 1";
        const wxString prefixo = lista.nome + "_";
        for (const Coluna& coluna : lista.colunas) {
            if (coluna.lookup) {
                do_lookup(coluna, "i", prefixo, nome(lista.nome) + " i, ", " AND " + condicao + " LIMIT 1");
            }
            else if (na_pesquisa(coluna)) {
                adicionar(coluna, prefixo, "(SELECT i." + nome(coluna.nome) + " FROM " + nome(lista.nome) +
                    " i WHERE " + condicao + " LIMIT 1)");
            }
        }
    }
}

void ClassCadastro::LerOrdemFixa(void)
{
    for (const ClassEstrutura::Ordem& ordem : ClassEstrutura::LerOrdem(Estrutura())) {
        Json::json_pointer campo;
        campo.push_back(ordem.campo);
        const auto coluna = std::find_if(pesquisa.begin(), pesquisa.end(), [&](const ColunaPesquisa& item) {
            return item.coluna.campo == campo && !item.sql.StartsWith("("); }); // nao o de uma lista ou de um lookup
        if (coluna == pesquisa.end()) {
            throw ERPException(wxString::Format(L"O campo \"%s\", da ordem, não está na pesquisa.", wxString::FromUTF8(ordem.campo)));
        }
        ordem_fixa.push_back({ coluna->coluna.nome, ordem.decrescente });
    }
}

wxString ClassCadastro::Titulo(void) const
{
    return wxString::FromUTF8(Estrutura().value("caption", ""));
}

std::vector<DataSet::Coluna> ClassCadastro::Colunas(void) const
{
    std::vector<DataSet::Coluna> lista;
    for (const ColunaPesquisa& item : pesquisa) {
        lista.push_back({ item.coluna.nome, false, item.coluna.caption });
    }
    return lista;
}

// Nome e valor de cada bit em uso.
std::vector<std::pair<wxString, long long>> ClassCadastro::Flags(const Coluna& coluna)
{
    std::vector<std::pair<wxString, long long>> flags;
    long long bit = 1;
    for (const std::string& nome : coluna.no->value("flags", std::vector<std::string>())) {
        if (!nome.empty()) {
            flags.push_back({ wxString::FromUTF8(nome), bit });
        }
        bit <<= 1;
    }
    return flags;
}

wxString ClassCadastro::Caption(const Coluna& coluna, const wxString& valor)
{
    if (coluna.tipo == "data") { // "2026-12-24"
        wxDateTime data;
        return data.ParseISODate(valor.Left(10)) ? DateTextCtrl::DataParaTexto(data) + valor.Mid(10) : valor;
    }
    const ClassMascara mascara(*coluna.no);
    if (mascara.Existe()) {
        return mascara.Mostrar(valor);
    }
    if (coluna.tipo == "decimal") {
        return FormatarNumero(valor, std::min(coluna.no->value("precisao", 0), +ClassEstrutura::MAXIMO_PRECISAO));
    }
    if (coluna.tipo == "sim_nao") {
        return valor == "1" ? wxString("Sim") : wxString(L"Não");
    }
    if (coluna.tipo == "flags") {
        long long bits = 0;
        valor.ToLongLong(&bits);
        wxString nomes;
        for (const auto& flag : Flags(coluna)) {
            if (bits & flag.second) {
                nomes += (nomes.empty() ? "" : ", ") + flag.first;
            }
        }
        return nomes;
    }
    const auto opcoes = coluna.no->find("opcoes");
    if (opcoes != coluna.no->end()) {
        for (const Json& opcao : *opcoes) {
            if (wxString::FromUTF8(opcao.value("valor", "")) == valor) {
                return wxString::FromUTF8(opcao.value("caption", ""));
            }
        }
    }
    return valor;
}

wxString ClassCadastro::SqlOrdem(const Coluna& coluna) const
{
    const wxString nome = database.EscaparNome(coluna.nome);
    const auto opcoes = coluna.no->find("opcoes");
    if (opcoes != coluna.no->end() && !opcoes->empty()) { // pelo texto que aparece, e nao pelo valor
        wxString caption = "CASE";
        for (const Json& opcao : *opcoes) {
            caption += " WHEN " + nome + " = " + database.Escapar(wxString::FromUTF8(opcao.value("valor", ""))) +
                " THEN " + database.Escapar(wxString::FromUTF8(opcao.value("caption", "")));
        }
        return database.SqlSemAcentos(caption + " ELSE " + nome + " END");
    }
    const bool numero = Numerico(coluna.tipo) || coluna.tipo == "sim_nao";
    return numero ? nome : database.SqlSemAcentos(nome);
}

// Condicao para a palavra, ja sem acentos, estar na coluna como ela aparece na lista.
wxString ClassCadastro::Contem(const Coluna& coluna, const wxString& palavra) const
{
    const wxString nome = database.EscaparNome(coluna.nome);
    if (coluna.tipo == "flags") {
        long long bits = 0;
        for (const auto& flag : Flags(coluna)) {
            bits |= SemAcentos(flag.first).Contains(palavra) ? flag.second : 0;
        }
        return wxString::Format("(%s & %lld) <> 0", nome, bits);
    }
    wxString valores;
    const auto opcoes = coluna.no->find("opcoes");
    if (opcoes != coluna.no->end()) {
        for (const Json& opcao : *opcoes) {
            if (SemAcentos(wxString::FromUTF8(opcao.value("caption", ""))).Contains(palavra)) {
                valores += (valores.empty() ? "" : ", ") + database.Escapar(wxString::FromUTF8(opcao.value("valor", "")));
            }
        }
        if (coluna.tipo == "lista_fechada") {
            return valores.empty() ? wxString("0 = 1") : nome + " IN (" + valores + ")";
        }
    }
    wxString procurada = palavra;
    const ClassMascara mascara(*coluna.no);
    if (mascara.Existe()) { // como esta no banco, quase sempre sem os sinais
        procurada = mascara.ParaBanco(palavra).Lower();
        if (procurada.empty()) {
            return "0 = 1";
        }
    }
    else if (coluna.tipo == "decimal") { // "2,50" vira "2.5"
        TextoNumero numero;
        if (LerTextoNumero(palavra, numero)) {
            procurada = numero.Texto(".");
        }
    }
    else if (coluna.tipo == "data") { // "24/12/2026" vira "2026-12-24"
        procurada = DateTextCtrl::TextoParaBusca(palavra);
    }
    return database.SqlSemAcentos(nome) + " LIKE " + database.Escapar("%" + EscaparLike(procurada) + "%") + " ESCAPE '!'" +
        (valores.empty() ? wxString() : " OR " + nome + " IN (" + valores + ")");
}

DataSet ClassCadastro::Pesquisar(const wxString& texto, int pular, int quantidade,
    const std::vector<OrdemCampo>& pedida)
{
    const std::vector<OrdemCampo>& ordem = OrdemFixa() ? ordem_fixa : pedida;
    const wxArrayString palavras = wxStringTokenize(SemAcentos(texto));
    wxString campos;
    std::vector<const Coluna*> usadas;
    for (const ColunaPesquisa& item : pesquisa) {
        usadas.push_back(&item.coluna);
        campos += (campos.empty() ? "" : ", ") + item.sql + " AS " + database.EscaparNome(item.coluna.nome);
    }
    wxString filtro;
    for (const wxString& palavra : palavras) {
        wxString condicao;
        for (const Coluna* coluna : usadas) {
            if (coluna->tipo != "sim_nao") { // "s" nao pode achar todo "Sim"
                condicao += (condicao.empty() ? "" : " OR ") + Contem(*coluna, palavra);
            }
        }
        filtro += (filtro.empty() ? " WHERE (" : " AND (") + condicao + ")";
    }

    wxString escolhida;
    for (const OrdemCampo& campo : ordem) {
        for (const Coluna* coluna : usadas) {
            if (coluna->nome == campo.coluna) {
                escolhida += SqlOrdem(*coluna) + (campo.decrescente ? " DESC, " : ", ");
            }
        }
    }
    wxString padrao;
    if (!palavras.empty()) {
        padrao = "CASE WHEN " + database.EscaparNome(usadas[0]->nome) + " = " +
            database.Escapar(texto.Strip(wxString::both)) + " THEN 0 ELSE 1 END, ";
    }
    if (usadas.size() > 1 && usadas[1]->tipo == "texto") {
        const wxString nome = database.SqlSemAcentos(database.EscaparNome(usadas[1]->nome));
        if (!palavras.empty()) {
            padrao += "CASE WHEN " + nome + " LIKE " + database.Escapar(EscaparLike(wxJoin(palavras, ' ', 0)) + "%") +
                " ESCAPE '!' THEN 0 ELSE 1 END, ";
        }
        padrao += nome + ", 1";
    }
    else {
        padrao += usadas.size() > 1 ? "2, 1" : "1";
    }

    const wxString origem = database.EscaparNome(principal.nome) + " p" + (!derivada ? wxString(" WHERE p.u_delete IS NULL") :
        " JOIN " + database.EscaparNome(derivada->nome) + " d ON d." + database.EscaparNome(derivada->colunas[0].nome) +
        " = p." + database.EscaparNome(principal.colunas[0].nome) + " WHERE d.u_delete IS NULL") + SqlFiltrado(filtrados, "p");
    DataSet dados = database.Execute("SELECT * FROM (SELECT " + campos + " FROM " + origem + ") r" + filtro + " ORDER BY " +
        (escolhida.empty() ? padrao : escolhida + "1") + wxString::Format(" LIMIT %d OFFSET %d", quantidade, pular));
    for (size_t i = 1; i < usadas.size(); i++) {
        if (usadas[i]->tipo == "flags" || ClassMascara(*usadas[i]->no).Existe() || usadas[i]->no->contains("opcoes")) {
            dados.colunas[i].numerica = false; // aparece como texto
        }
    }
    for (auto& linha : dados.linhas) {
        for (size_t i = 1; i < usadas.size(); i++) { // a chave fica como esta
            linha[i] = Caption(*usadas[i], linha[i]);
        }
    }
    return dados;
}

wxString ClassCadastro::SqlFiltrado(const std::vector<Filtrado>& filtrados, const wxString& apelido) const
{
    wxString sql;
    for (const Filtrado& filtrado : filtrados) {
        if (!filtrado.coluna.empty()) {
            sql += " AND " + apelido + "." + database.EscaparNome(filtrado.coluna) + " " + (filtrado.operador.empty() ? wxString("=") : filtrado.operador) +
                (filtrado.operador.StartsWith("IS ") ? wxString() : filtrado.operador == "IN" ? " (" + filtrado.valor + ")" : " " + database.Escapar(filtrado.valor));
        }
    }
    return sql;
}

void ClassCadastro::PorColuna(Json& registro, const Filtrado& valor) const
{
    for (const Coluna& coluna : principal.colunas) {
        if (coluna.nome.IsSameAs(valor.coluna, false)) {
            registro[coluna.campo] = coluna.lookup ? LerLookup(*coluna.lookup, valor.valor) : DoBanco(coluna, valor.valor);
        }
    }
}

wxString ClassCadastro::Filtro(const Tabela& tabela, const wxString& chave, bool excluido) const
{
    return " WHERE " + database.EscaparNome(tabela.colunas[0].nome) + " = " + database.Escapar(chave) +
        (excluido ? " AND u_delete IS NOT NULL" : " AND u_delete IS NULL");
}

wxString ClassCadastro::SqlUsuario(void) const
{
    return database.Usuario() > 0 ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
}

wxString ClassCadastro::SqlEdicao(void) const
{
    return "u_edit = " + SqlUsuario() + ", ts_edit = " + database.SqlAgora();
}

Json ClassCadastro::Ler(const wxString& chave)
{
    return Ler(chave, false);
}

Json ClassCadastro::LerExcluido(const wxString& chave)
{
    return Ler(chave, true);
}

Json ClassCadastro::Ler(const wxString& chave, bool excluido)
{
    const wxString aviso = excluido ? L"Este registro já foi restaurado." : L"Este registro não existe mais.";
    if (!derivada) {
        return LerRegistro(chave, Filtro(principal, chave, excluido), aviso);
    }
    const std::vector<Json> linhas = LerLinhas(*derivada, Filtro(*derivada, chave, excluido));
    if (linhas.empty()) {
        throw ERPException(aviso);
    }
    Json registro = LerOrigem(chave);
    for (const Json::json_pointer& campo : CamposProprios()) {
        registro[campo] = linhas[0].at(campo);
    }
    return registro;
}

Json ClassCadastro::LerOrigem(const wxString& chave) const
{
    return LerRegistro(chave, " WHERE " + database.EscaparNome(principal.colunas[0].nome) + " = " + database.Escapar(chave),
        L"Este registro não existe mais.");
}

Json ClassCadastro::LerRegistro(const wxString& chave, const wxString& filtro, const wxString& aviso) const
{
    const std::vector<Json> linhas = LerLinhas(principal, filtro);
    if (linhas.empty()) {
        throw ERPException(aviso);
    }
    Json registro = linhas[0];
    for (const Tabela& lista : listas) {
        registro[lista.lista] = LerLinhas(lista, " WHERE " + database.EscaparNome(lista.ligacao) + " = " +
            database.Escapar(chave) + " AND u_delete IS NULL ORDER BY 1");
    }
    return registro;
}

std::vector<Json> ClassCadastro::LerLinhas(const Tabela& tabela, const wxString& filtro) const
{
    wxString campos;
    for (const Coluna& coluna : tabela.colunas) {
        const wxString nome = database.EscaparNome(coluna.nome);
        campos += (campos.empty() ? "" : ", ") + (coluna.tipo == "arquivo" ? "HEX(" + nome + ")" :
            coluna.tipo == "imagem" ? "LENGTH(" + nome + ")" : nome); // a imagem so e lida quando aparecer
    }
    std::vector<Json> registros;
    for (const auto& linha : database.Execute("SELECT " + campos + " FROM " + database.EscaparNome(tabela.nome) + filtro).linhas) {
        Json registro = tabela.vazio;
        for (size_t i = 0; i < tabela.colunas.size(); i++) {
            const Coluna& coluna = tabela.colunas[i];
            if (coluna.tipo == "imagem") {
                ArquivoBanco arquivo{ tabela.nome, coluna.nome, tabela.colunas[0].nome, linha[0] };
                registro[coluna.campo] = linha[i].ToLong(&arquivo.bytes) && arquivo.bytes > 0 ? arquivo.Texto().utf8_string() : std::string();
                continue;
            }
            registro[coluna.campo] = coluna.lookup ? LerLookup(*coluna.lookup, linha[i]) : DoBanco(coluna, linha[i]);
        }
        registros.push_back(registro);
    }
    return registros;
}

wxString ClassCadastro::LerArquivo(const wxString& endereco) const
{
    const ArquivoBanco arquivo = ArquivoBanco::Ler(endereco);
    const DataSet dados = database.Execute("SELECT HEX(" + database.EscaparNome(arquivo.coluna) + ") FROM " +
        database.EscaparNome(arquivo.tabela) + " WHERE " + database.EscaparNome(arquivo.coluna_chave) + " = " + database.Escapar(arquivo.chave));
    if (dados.linhas.empty() || dados.linhas[0][0].empty()) {
        throw ERPException(L"O arquivo não está mais no banco.");
    }
    return dados.linhas[0][0].Lower();
}

wxString ClassCadastro::SqlDoLookup(const Coluna& coluna, const wxString& apelido) const
{
    const wxString nome = apelido + "." + database.EscaparNome(coluna.nome);
    const Json& banco = coluna.no->at("banco");
    const auto outra = [&](const char* atributo) { return database.EscaparNome(wxString::FromUTF8(banco.at(atributo).get<std::string>())); };
    return !banco.contains("tabela") ? nome :
        "(SELECT o." + outra("exibir") + " FROM " + outra("tabela") + " o WHERE o." + outra("chave") + " = " + nome + ")";
}

Json ClassCadastro::LerLookup(const Json& no, const wxString& chave) const
{
    return LerLookup(*CriarLookup(no), chave);
}

wxString ClassCadastro::ChaveLookup(const Json& no, const Json& valor)
{
    return TextoDoJson(valor.at(CriarLookup(no)->campo_chave));
}

Json ClassCadastro::ProcurarLookup(const Json& no, const std::string& campo, const wxString& digitado, const Filtrado& filtrado) const
{
    const std::shared_ptr<const Lookup> lookup = CriarLookup(no);
    const auto coluna = std::find_if(lookup->colunas.begin(), lookup->colunas.end(), [&](const Coluna& outra) {
        return outra.campo.back() == campo; });
    if (coluna == lookup->colunas.end()) {
        throw ERPException(wxString::Format(L"%s: o campo \"%s\" não tem uma coluna no banco.",
            wxString::FromUTF8(no.value("caption", "")), wxString::FromUTF8(campo)));
    }
    const wxString titulo = wxString::FromUTF8(no.value("caption", ""));
    const wxString nome = database.EscaparNome(coluna->nome);
    const wxString valor = ClassMascara(*coluna->no).ParaBanco(digitado.Strip(wxString::both));
    wxString igual;
    if (Numerico(coluna->tipo)) { // o MySQL acharia o 12 com "12abc"
        long long numero = 0;
        igual = valor.ToLongLong(&numero) ? nome + wxString::Format(" = %lld", numero) : wxString("0 = 1");
    }
    else {
        igual = database.SqlMinusculas(nome) + " = " + database.SqlMinusculas(database.Escapar(valor));
    }
    const auto achado = LerRepetido(database.Execute("SELECT " + database.EscaparNome(lookup->chave) + ", u_delete, ts_delete FROM " +
        database.EscaparNome(lookup->tabela) + " l WHERE " + igual + SqlFiltrado({ filtrado }, "l") + " ORDER BY u_delete IS NOT NULL LIMIT 1"));
    if (!achado) {
        throw ERPException(wxString::Format(L"%s: nenhum registro com %s \"%s\".", titulo, wxString::FromUTF8(coluna->no->value("caption", campo)), digitado));
    }
    if (!achado->excluido_por.empty()) {
        throw ERPException(wxString::Format(L"%s: o registro com %s \"%s\" foi excluído%s.", titulo, wxString::FromUTF8(coluna->no->value("caption", campo)), digitado, Exclusao(*achado)));
    }
    return LerLookup(*lookup, achado->chave);
}

Json ClassCadastro::Buscar(const Json& no, const std::string& campo, const wxString& valor) const
{
    const Json& campos = no.at("campos");
    const Json& busca = campos.at(campo).at("busca");
    const auto nome = [&](const Json& texto) { return database.EscaparNome(wxString::FromUTF8(texto.get<std::string>())); };
    std::vector<std::string> destinos;
    wxString colunas;
    for (const auto& item : busca.at("preenche").items()) {
        destinos.push_back(item.key());
        colunas += (colunas.empty() ? "" : ", ") + nome(item.value());
    }
    const DataSet dados = database.Execute("SELECT " + colunas + " FROM " + nome(busca.at("tabela")) + " WHERE " +
        nome(busca.at("coluna")) + " = " + database.Escapar(valor) + " AND u_delete IS NULL ORDER BY 1 LIMIT 1");
    Json achado = Json::object();
    for (size_t i = 0; i < destinos.size() && !dados.linhas.empty(); i++) {
        const wxString& texto = dados.linhas[0][i];
        if (!texto.empty()) {
            const Json& destino = campos.at(destinos[i]);
            const bool lookup = destino.at("banco").value("gravar", "") == "lookup";
            achado[destinos[i]] = lookup ? LerLookup(destino, texto) : Json(texto.utf8_string());
        }
    }
    return achado;
}

Json ClassCadastro::LerLookup(const Lookup& lookup, const wxString& chave) const
{
    wxString campos;
    Json valor = Json::object();
    for (const Coluna& coluna : lookup.colunas) {
        campos += (campos.empty() ? "" : ", ") + SqlDoLookup(coluna, "l");
        const bool eh_chave = coluna.campo == lookup.campo_chave;
        valor[coluna.campo] = DoBanco(coluna, eh_chave ? chave : wxString());
    }
    if (chave.empty()) {
        return valor;
    }
    const DataSet dados = database.Execute("SELECT " + campos + " FROM " + database.EscaparNome(lookup.tabela) +
        " l WHERE l." + database.EscaparNome(lookup.chave) + " = " + database.Escapar(chave));
    for (size_t i = 0; i < lookup.colunas.size() && !dados.linhas.empty(); i++) {
        valor[lookup.colunas[i].campo] = DoBanco(lookup.colunas[i], dados.linhas[0][i]);
    }
    return valor;
}

Json ClassCadastro::Incluir(const Json& registro, const FuncaoAoGravar& ao_gravar)
{
    Transacao transacao(database);
    Conferir(registro, true);
    wxString chave = derivada ? Chave(registro) : wxString();
    Json antes = vazio;
    if (chave.empty()) {
        chave = Inserir(principal, registro);
    }
    else { // aproveita o registro de origem que ja existe
        ConferirOrigem(chave);
        antes = LerOrigem(chave);
        Restaurar(principal, chave);
        Atualizar(principal, antes, registro);
    }
    for (const Tabela& lista : listas) {
        GravarLista(lista, chave, antes.at(lista.lista), antes.at(lista.lista), registro.at(lista.lista));
    }
    if (derivada) {
        Json com_chave = registro;
        com_chave[CampoChave()] = DoBanco(principal.colunas[0], chave);
        Inserir(*derivada, com_chave);
    }
    const Json gravado = Ler(chave);
    if (ao_gravar) {
        ao_gravar(gravado);
    }
    transacao.Confirmar();
    return gravado;
}

Json ClassCadastro::Alterar(const Json& registro, const Json& lido, const FuncaoAoGravar& ao_gravar)
{
    Transacao transacao(database);
    const wxString chave = Chave(registro);
    const Json antes = Ler(chave);
    Conferir(registro, false);
    Atualizar(principal, antes, registro);
    if (derivada) {
        Atualizar(*derivada, antes, registro);
    }
    for (const Tabela& lista : listas) {
        GravarLista(lista, chave, antes.at(lista.lista), (lido.is_null() ? antes : lido).at(lista.lista), registro.at(lista.lista));
    }
    const Json gravado = Ler(chave);
    if (ao_gravar) {
        ao_gravar(gravado);
    }
    transacao.Confirmar();
    return gravado;
}

wxString ClassCadastro::Inserir(const Tabela& tabela, const Json& registro, const wxString& dono)
{
    wxString campos, valores;
    if (!dono.empty()) {
        campos = database.EscaparNome(tabela.ligacao) + ", ";
        valores = database.Escapar(dono) + ", ";
    }
    for (size_t i = tabela.auto_incremento ? 1 : 0; i < tabela.colunas.size(); i++) {
        campos += database.EscaparNome(tabela.colunas[i].nome) + ", ";
        valores += ParaSql(tabela.colunas[i], Valor(tabela.colunas[i], registro)) + ", ";
    }
    database.Execute("INSERT INTO " + database.EscaparNome(tabela.nome) + "(" + campos + "u_insert, ts_insert) VALUES(" +
        valores + SqlUsuario() + ", " + database.SqlAgora() + ")");
    return tabela.auto_incremento ? wxString::Format("%lld", database.UltimoId()) :
        TextoDoJson(Valor(tabela.colunas[0], registro));
}

void ClassCadastro::Atualizar(const Tabela& tabela, const Json& antes, const Json& registro)
{
    wxString valores;
    for (size_t i = 1; i < tabela.colunas.size(); i++) {
        const Coluna& coluna = tabela.colunas[i];
        const Json& valor = Valor(coluna, registro);
        if (coluna.tipo == "senha" && valor == "") {
            continue; // fica a que ja estava gravada
        }
        if (coluna.tipo == "imagem") { // o endereco quer dizer que ela nao mudou, e comparar com a do banco leria o conteudo
            const wxString imagem = TextoDoJson(valor);
            if (ArquivoBanco::Eh(imagem) || (imagem.empty() && TextoDoJson(Valor(coluna, antes)).empty())) {
                continue;
            }
            valores += database.EscaparNome(coluna.nome) + " = " + ParaSql(coluna, valor) + ", ";
            continue;
        }
        const wxString sql = ParaSql(coluna, valor);
        if (coluna.tipo == "senha" || sql != ParaSql(coluna, Valor(coluna, antes))) {
            valores += database.EscaparNome(coluna.nome) + " = " + sql + ", ";
        }
    }
    if (!valores.empty()) {
        database.Execute("UPDATE " + database.EscaparNome(tabela.nome) + " SET " + valores + SqlEdicao() +
            Filtro(tabela, TextoDoJson(Valor(tabela.colunas[0], registro))));
    }
}

// "antes" e o que esta no banco agora, e "lido", o que estava quando a pessoa comecou.
void ClassCadastro::GravarLista(const Tabela& lista, const wxString& dono, const Json& antes, const Json& lido, Json itens)
{
    ClassEstrutura::AcertarPadrao(itens, lista.padrao);
    const auto procurar = [&](const Json& onde, const Json& item) {
        const Json& chave = Valor(lista.colunas[0], item);
        return std::find_if(onde.begin(), onde.end(), [&](const Json& outro) {
            return !chave.is_null() && Valor(lista.colunas[0], outro) == chave; });
    };
    for (const Json& item : antes) {
        if (procurar(itens, item) == itens.end() && procurar(lido, item) != lido.end()) {
            ExcluirLinha(lista, TextoDoJson(Valor(lista.colunas[0], item)));
        }
    }
    for (const Json& item : itens) {
        const auto original = procurar(lido, item);
        if (original != lido.end() && *original == item) {
            continue; // vale o que estiver no banco, mesmo que outra pessoa tenha mudado
        }
        const auto anterior = procurar(antes, item);
        if (anterior != antes.end()) {
            Atualizar(lista, *anterior, item);
        }
        else {
            Inserir(lista, item, dono); // novo, ou excluido por outra pessoa enquanto este era editado
        }
    }
}

const Json& ClassCadastro::Valor(const Coluna& coluna, const Json& registro)
{
    const Json& valor = registro.at(coluna.campo);
    return coluna.lookup ? valor.at(coluna.lookup->campo_chave) : valor;
}

bool ClassCadastro::Vazio(const Coluna& coluna, const Json& registro)
{
    if (Blob(coluna.tipo)) {
        return false;
    }
    const wxString texto = TextoDoJson(Valor(coluna, registro));
    return (coluna.tipo == "senha" ? texto : texto.Strip(wxString::both)).empty() ||
        (coluna.tipo == "flags" && texto == "0"); // nada marcado
}

void ClassCadastro::Excluir(const Json& registro, const FuncaoAoGravar& ao_excluir)
{
    Transacao transacao(database);
    const wxString chave = Chave(registro);
    if (database.Execute("SELECT 1 FROM " + database.EscaparNome(Propria().nome) + Filtro(Propria(), chave)).linhas.empty()) {
        throw ERPException(L"Este registro não existe mais.");
    }
    if (!derivada) {
        ConferirHerdeiros(chave);
    }
    ExcluirLinha(Propria(), chave); // os itens das listas ficam como estao, e voltam com ele
    if (ao_excluir) {
        ao_excluir(registro);
    }
    transacao.Confirmar();
}

// Procura nos layouts os cadastros que herdam deste: um novo entra sozinho aqui.
void ClassCadastro::ConferirHerdeiros(const wxString& chave) const
{
    wxArrayString arquivos;
    wxDir::GetAllFiles(wxPathOnly(Arquivo(layout)), &arquivos, "*.struct.json", wxDIR_FILES);
    wxString nomes;
    for (const wxString& arquivo : arquivos) {
        const Json outro = LerJson(arquivo);
        if (!outro.contains("herda") || outro.at("herda").value("layout", "") != layout.utf8_string()) {
            continue;
        }
        const wxString tabela = wxString::FromUTF8(outro.at("banco").value("tabela", ""));
        const wxString coluna = wxString::FromUTF8(outro.at("herda").value("coluna", ""));
        if (!database.Execute("SELECT 1 FROM " + database.EscaparNome(tabela) + " WHERE " + database.EscaparNome(coluna) +
                " = " + database.Escapar(chave) + " AND u_delete IS NULL").linhas.empty()) {
            nomes += (nomes.empty() ? "" : ", ") + wxString::FromUTF8(outro.value("caption", ""));
        }
    }
    if (!nomes.empty()) {
        throw ERPException(wxString::Format(
            L"Este registro ainda é usado em: %s.\n\nPara excluir daqui, exclua primeiro de lá.", nomes));
    }
}

void ClassCadastro::ExcluirLinha(const Tabela& tabela, const wxString& chave)
{
    if (database.Usuario() <= 0) {
        throw ERPException(L"Entre no ERP com um usuário para excluir.");
    }
    database.Execute("UPDATE " + database.EscaparNome(tabela.nome) + " SET u_delete = " + SqlUsuario() +
        ", ts_delete = " + database.SqlAgora() + Filtro(tabela, chave));
}

std::optional<ClassCadastro::Excluido> ClassCadastro::ProcurarExcluido(const wxString& texto)
{
    const auto procurar = [&](const Tabela& tabela) -> std::optional<Excluido> {
        for (const Coluna& coluna : tabela.colunas) {
            if (!coluna.unico || texto.Strip(wxString::both).empty()) {
                continue;
            }
            auto achado = ProcurarRepetido(tabela, coluna, texto.utf8_string(), wxEmptyString);
            if (achado && derivada) {
                achado = Situacao(*derivada, achado->chave); // o que vale e ele estar excluido daqui
            }
            if (achado && !achado->excluido_por.empty()) {
                return Excluido{ achado->chave, AvisoExcluido(*achado) };
            }
        }
        return std::nullopt;
    };
    const auto achado = procurar(principal);
    return achado || !derivada ? achado : procurar(*derivada);
}

bool ClassCadastro::TemRegistros(void)
{
    return !database.Execute("SELECT 1 FROM " + database.EscaparNome(principal.nome) + " p" + (!derivada ? wxString() :
        " JOIN " + database.EscaparNome(derivada->nome) + " d ON d." + database.EscaparNome(derivada->colunas[0].nome) + " = p." +
        database.EscaparNome(principal.colunas[0].nome)) + " WHERE 1 = 1" + SqlFiltrado(filtrados, "p") + " LIMIT 1").linhas.empty();
}

Json ClassCadastro::Restaurar(const wxString& chave)
{
    Transacao transacao(database);
    const Json registro = LerExcluido(chave);
    for (const Tabela* tabela : std::initializer_list<const Tabela*>{ &principal, &Propria() }) { // sao a mesma, se ele nao herda de outro
        for (const Coluna& coluna : tabela->colunas) {
            const Json& valor = Valor(coluna, registro);
            if (!coluna.unico || TextoDoJson(valor).Strip(wxString::both).empty()) {
                continue;
            }
            const auto achado = ProcurarRepetido(*tabela, coluna, valor, chave);
            if (achado && achado->excluido_por.empty()) {
                throw CampoException(wxString::Format(L"Não dá para restaurar: já existe outro registro com \"%s\" no campo \"%s\".",
                    Caption(coluna, TextoDoJson(valor)), coluna.caption), coluna.campo.to_string());
            }
        }
        Restaurar(*tabela, chave);
    }
    const Json restaurado = Ler(chave);
    transacao.Confirmar();
    return restaurado;
}

// Nao muda nada se a linha nao estiver excluida.
void ClassCadastro::Restaurar(const Tabela& tabela, const wxString& chave)
{
    database.Execute("UPDATE " + database.EscaparNome(tabela.nome) + " SET u_delete = NULL, ts_delete = NULL, " +
        SqlEdicao() + Filtro(tabela, chave, true));
}

wxString ClassCadastro::Chave(const Json& registro) const
{
    return TextoDoJson(registro.at(principal.colunas[0].campo));
}

wxString ClassCadastro::Descricao(const Json& registro) const
{
    const bool tem_outro = principal.colunas.size() > 1 && !Blob(principal.colunas[1].tipo) && !principal.colunas[1].lookup;
    return Chave(registro) + (tem_outro ? " - " +
        Caption(principal.colunas[1], TextoDoJson(registro.at(principal.colunas[1].campo))) : wxString());
}

void ClassCadastro::Conferir(const Json& registro, bool novo)
{
    const auto conferir = [&](const Tabela& tabela) {
        for (size_t i = 0; i < tabela.colunas.size(); i++) {
            const Coluna& coluna = tabela.colunas[i];
            const bool chave = i == 0;
            if (chave && (!novo || principal.auto_incremento)) {
                continue;
            }
            const bool vazio = Vazio(coluna, registro);
            if (coluna.tipo == "senha" && vazio && !novo) {
                continue; // fica a que ja estava gravada
            }
            if (vazio && (chave || coluna.requerido)) {
                throw CampoException(wxString::Format(L"Preencha o campo \"%s\".", coluna.caption), coluna.campo.to_string());
            }
            if (!vazio && (chave || coluna.unico)) {
                ConferirUnico(tabela, coluna, registro, novo);
            }
        }
    };
    conferir(principal);
    if (derivada) {
        conferir(*derivada);
    }
    for (const Tabela& lista : listas) {
        for (const Json& item : registro.at(lista.lista)) {
            for (size_t i = 1; i < lista.colunas.size(); i++) {
                if (lista.colunas[i].requerido && Vazio(lista.colunas[i], item)) {
                    throw CampoException(wxString::Format(L"Preencha o campo \"%s\" em todos os itens da lista.",
                        lista.colunas[i].caption), lista.lista.to_string());
                }
            }
        }
    }
}

void ClassCadastro::ConferirUnico(const Tabela& tabela, const Coluna& coluna, const Json& registro, bool novo)
{
    const Json& valor = Valor(coluna, registro);
    // Um registro novo pode aproveitar um de origem, que entao ja tem chave.
    const auto achado = ProcurarRepetido(tabela, coluna, valor, novo && !derivada ? wxString() : Chave(registro));
    if (!achado) {
        return;
    }
    const std::string campo = coluna.campo.to_string();
    const wxString repetido = wxString::Format(L"Já existe outro registro com \"%s\" no campo \"%s\"",
        Caption(coluna, TextoDoJson(valor)), coluna.caption);
    if (derivada && &tabela == &principal) {
        if (!novo) {
            throw CampoException(repetido + L", em " + titulo_origem + "." +
                (achado->excluido_por.empty() ? wxString() : L"\n\nEle foi excluído" + Exclusao(*achado) + "."), campo);
        }
        ConferirOrigem(achado->chave);
        throw ExistenteException(wxString::Format(L"\"%s\" já está em %s, mas ainda não em %s.%s",
            Descricao(LerOrigem(achado->chave)), titulo_origem, Titulo(), achado->excluido_por.empty() ? wxString() :
            wxString::Format(L"\n\nO cadastro em %s foi excluído%s, e vai ser restaurado quando você gravar.",
                titulo_origem, Exclusao(*achado))), campo, achado->chave, false);
    }
    if (!achado->excluido_por.empty()) {
        throw ExcluidoException(AvisoExcluido(*achado), campo, achado->chave);
    }
    throw CampoException(repetido + ".", campo);
}

void ClassCadastro::ConferirOrigem(const wxString& chave)
{
    const auto aqui = Situacao(*derivada, chave);
    if (!aqui) {
        return;
    }
    const std::string campo = principal.colunas[std::min<size_t>(1, principal.colunas.size() - 1)].campo.to_string();
    if (!aqui->excluido_por.empty()) {
        throw ExcluidoException(AvisoExcluido(*aqui), campo, chave);
    }
    throw ExistenteException(wxString::Format(L"\"%s\" já está em %s.", Descricao(LerOrigem(chave)), Titulo()),
        campo, chave, true);
}

void ClassCadastro::ConferirCampo(const Json& registro, const Json::json_pointer& campo)
{
    for (const Coluna& coluna : principal.colunas) {
        if (derivada && coluna.unico && coluna.campo == campo && !Vazio(coluna, registro)) {
            ConferirUnico(principal, coluna, registro, true);
        }
    }
}

std::optional<ClassCadastro::Repetido> ClassCadastro::LerRepetido(const DataSet& dados)
{
    if (dados.linhas.empty()) {
        return std::nullopt;
    }
    return Repetido{ dados.linhas[0][0], dados.linhas[0][1], dados.linhas[0][2] };
}

std::optional<ClassCadastro::Repetido> ClassCadastro::Situacao(const Tabela& tabela, const wxString& chave) const
{
    const wxString nome_chave = database.EscaparNome(tabela.colunas[0].nome);
    return LerRepetido(database.Execute("SELECT " + nome_chave + ", u_delete, ts_delete FROM " +
        database.EscaparNome(tabela.nome) + " WHERE " + nome_chave + " = " + database.Escapar(chave) +
        " ORDER BY u_delete IS NOT NULL LIMIT 1"));
}

std::optional<ClassCadastro::Repetido> ClassCadastro::ProcurarRepetido(const Tabela& tabela, const Coluna& coluna,
    const Json& valor, const wxString& chave)
{
    const wxString nome = database.EscaparNome(coluna.nome);
    const wxString nome_chave = database.EscaparNome(tabela.colunas[0].nome);
    const bool texto = valor.is_string() && !Numerico(coluna.tipo);
    const wxString igual = !texto ? nome + " = " + ParaSql(coluna, valor) :
        database.SqlMinusculas("TRIM(" + nome + ")") + " = " +
        database.SqlMinusculas(database.Escapar(ClassMascara(*coluna.no).ParaBanco(TextoDoJson(valor).Strip(wxString::both))));
    return LerRepetido(database.Execute("SELECT " + nome_chave + ", u_delete, ts_delete FROM " +
        database.EscaparNome(tabela.nome) + " WHERE " + igual +
        (chave.empty() ? wxString() : " AND " + nome_chave + " <> " + database.Escapar(chave)) +
        " ORDER BY u_delete IS NOT NULL LIMIT 1"));
}

wxString ClassCadastro::Exclusao(const Repetido& repetido) const
{
    wxDateTime data;
    const wxString quando = data.ParseISOCombined(repetido.excluido_em.Left(19), ' ') ?
        DateTextCtrl::DataParaTexto(data) + data.Format(L" às %H:%M") : repetido.excluido_em;
    return wxString::Format(L" por %s em %s", ClassUsuario(database).Nome(repetido.excluido_por), quando);
}

wxString ClassCadastro::AvisoExcluido(const Repetido& repetido)
{
    return wxString::Format(L"O registro \"%s\" foi excluído%s%s.", Descricao(LerExcluido(repetido.chave)),
        derivada ? " de " + Titulo() : wxString(), Exclusao(repetido));
}

wxString ClassCadastro::ParaSql(const Coluna& coluna, const Json& valor) const
{
    if (valor.is_null()) {
        return "NULL";
    }
    if (coluna.tipo == "imagem") { // com o endereco, e uma linha nova com a imagem de outra
        const wxString texto = TextoDoJson(valor);
        return texto.empty() ? wxString("NULL") : "X" + database.Escapar(ArquivoBanco::Eh(texto) ? LerArquivo(texto) : texto);
    }
    if (coluna.tipo == "senha" || coluna.tipo == "arquivo") {
        const wxString texto = TextoDoJson(valor);
        return texto.empty() ? wxString("NULL") : coluna.tipo == "arquivo" ? "X" + database.Escapar(texto) :
            database.Escapar(coluna.no->value("recuperavel", false) ? Cifrar(texto) : GerarHashSenha(texto));
    }
    if (Blob(coluna.tipo)) {
        return database.Escapar(wxString::FromUTF8(valor.dump()));
    }
    if (valor.is_boolean()) {
        return valor.get<bool>() ? "1" : "0";
    }
    wxString texto = TextoDoJson(valor);
    if (Numerico(coluna.tipo) && valor.is_string()) {
        if (texto.empty()) {
            return "NULL";
        }
        texto.Replace(",", ".");
    }
    if (coluna.tipo == "data" && texto.empty()) {
        return "NULL"; // o MySQL nao aceita uma data vazia
    }
    return valor.is_number() ? texto : database.Escapar(ClassMascara(*coluna.no).ParaBanco(texto));
}

// O banco so devolve texto: o tipo do campo, e o exemplo do layout, dizem como
// o valor fica no JSON.
Json ClassCadastro::DoBanco(const Coluna& coluna, const wxString& texto) const
{
    const Json& modelo = coluna.modelo;
    if (coluna.tipo == "senha") {
        return ""; // o hash nao sai daqui
    }
    if (coluna.tipo == "arquivo") {
        return texto.Lower().utf8_string(); // em hexadecimal, como em LerArquivoHex()
    }
    if (Blob(coluna.tipo)) {
        if (texto.empty()) {
            return Esvaziar(modelo);
        }
        const Json blob = Json::parse(texto.utf8_string(), nullptr, false);
        if (blob.is_discarded()) {
            throw ERPException(wxString::Format(L"O campo \"%s\" não tem um JSON válido no banco.", coluna.caption));
        }
        return coluna.tipo == "objeto" && modelo.is_object() ? Completar(modelo, blob) : blob;
    }
    if (modelo.is_boolean() || (modelo.is_null() && coluna.tipo == "sim_nao")) {
        return texto == "1";
    }
    if (Numerico(coluna.tipo) || modelo.is_number()) {
        if (texto.empty()) {
            return Json();
        }
        // Numero que o JSON arredondaria continua como texto.
        const Json numero = Json::parse(texto.utf8_string(), nullptr, false);
        if (numero.is_number_integer() || (numero.is_number() && texto.length() <= 16)) {
            return numero;
        }
    }
    return texto.utf8_string();
}
