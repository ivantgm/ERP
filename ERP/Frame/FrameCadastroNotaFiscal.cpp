#include "FrameCadastroNotaFiscal.h"
#include "ClassComplemento.h"
#include "ClassDocumentoNFe.h"
#include "ClassInutilizacao.h"
#include "ClassNFCe.h"
#include "ClassNFe.h"
#include "ClassNotaDevolucao.h"
#include "ClassRegistro.h"
#include "ClassSefaz.h"
#include "ClassUsuario.h"
#include "FrameComplemento.h"
#include "FrameComunicacao.h"
#include "FrameContingencia.h"
#include "FrameEmail.h"
#include "FrameEspera.h"
#include "FrameImpressao.h"
#include "FramePesquisaNotaFiscal.h"
#include "FrameTexto.h"
#include "Util.h"
#include <wx/choicdlg.h>
#include <wx/filedlg.h>
#include <wx/wupdlock.h>
#include <algorithm>

using Json = FrameCadastroNotaFiscal::Json;

static const Json::json_pointer ITENS("/itens");

enum { ID_Transmitir = wxID_HIGHEST + 1, ID_Conferir, ID_SemSefaz, ID_Corrigir, ID_Complementar, ID_Cancelar, ID_VerCarta, ID_VerCancelamento, ID_XML, ID_Comunicacao, ID_Numeros, ID_Contingencia };

static const char* const ENVELOPE[] = {
    "16 16 3 1", "  c None", ". c #4A5568", "# c #FFFFFF",
    "                ",
    "                ",
    "................",
    ".##############.",
    ".#.##########.#.",
    ".##.########.##.",
    ".###.######.###.",
    ".####.####.####.",
    ".###.#.##.#.###.",
    ".##.###..###.##.",
    ".#.##########.#.",
    "..############..",
    ".##############.",
    "................",
    "                ",
    "                ",
};

FrameCadastroNotaFiscal::FrameCadastroNotaFiscal(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, "nota_fiscal", database), nota(*database)
{
    m_btnEmitir = AdicionarBotao("E&mitir", wxART_GO_FORWARD, [this] { Emitir(); });
    m_btnDanfe = AdicionarBotao("&DANFE", wxART_PRINT, [this] { MostrarDanfe(); });
    m_btnEmail = AdicionarBotao("E-ma&il", wxART_FILE_SAVE_AS, [this] { EnviarEmail(); });
    m_btnEmail->SetBitmap(wxBitmap(ENVELOPE)); // o wxWidgets nao tem um
    m_btnMais = AdicionarBotao("Mai&s", wxART_GO_DOWN, [this] { MostrarMais(); });
    m_aviso = new wxInfoBar(PainelCliente()->GetParent());
    m_aviso->AddButton(ID_Contingencia, "Ver as notas");
    m_aviso->Bind(wxEVT_BUTTON, [this](wxCommandEvent& event) {
        if (event.GetId() != ID_Contingencia) {
            event.Skip(); // o de fechar
            return;
        }
        try {
            VerContingencia();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    PainelCliente()->GetParent()->GetSizer()->Insert(1, m_aviso, 0, wxEXPAND);
    m_avisoConferir = new wxInfoBar(PainelCliente()->GetParent());
    m_avisoConferir->AddButton(ID_Conferir, "Conferir agora");
    m_avisoConferir->Bind(wxEVT_BUTTON, [this](wxCommandEvent& event) {
        if (event.GetId() != ID_Conferir) {
            event.Skip();
            return;
        }
        try {
            Conferir();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    PainelCliente()->GetParent()->GetSizer()->Insert(2, m_avisoConferir, 0, wxEXPAND);
    m_avisoNumeros = new wxInfoBar(PainelCliente()->GetParent());
    m_avisoNumeros->AddButton(ID_Numeros, L"Ver os números");
    m_avisoNumeros->Bind(wxEVT_BUTTON, [this](wxCommandEvent& event) {
        if (event.GetId() != ID_Numeros) {
            event.Skip();
            return;
        }
        try { // a tela abre na ultima empresa escolhida
            long long id = 0;
            empresa_do_aviso.ToLongLong(&id);
            ClassRegistro(ClassRegistro::CaminhoUsuario(*Database()) + "\\Inutilizacao").GravarInteiro("Empresa", id);
            wxCommandEvent abrir(wxEVT_MENU, ID_Inutilizacao);
            GetParent()->GetEventHandler()->ProcessEvent(abrir);
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    PainelCliente()->GetParent()->GetSizer()->Insert(3, m_avisoNumeros, 0, wxEXPAND);
    // A procura le todas as notas: ao abrir e, enquanto o aviso estiver na tela, ao voltar da outra janela.
    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent& event) {
        event.Skip();
        if (event.GetActive() && m_avisoNumeros->IsShown()) {
            CallAfter([this] { AvisarNumeros(); });
        }
    });
    AtualizarBotoes();
    SetSize(wxSize(std::max(GetSize().x, FromDIP(1080)), std::max(GetSize().y, FromDIP(620))));
    CentreOnParent();
    AvisarNumeros();
}

std::unique_ptr<FramePesquisa> FrameCadastroNotaFiscal::CriarPesquisa(void)
{
    return std::make_unique<FramePesquisaNotaFiscal>(this, Database());
}

void FrameCadastroNotaFiscal::AoIniciar(Json& registro)
{
    if (!proxima.is_null()) {
        registro = std::move(proxima);
        proxima = nullptr;
        return;
    }
    const DataSet dados = Database()->Execute("SELECT id_pessoa FROM empresa WHERE u_delete IS NULL LIMIT 2");
    if (dados.linhas.size() == 1) { // com uma so, nao ha o que escolher
        Cadastro().PorColuna(registro, { "id_empresa", dados.linhas[0][0] });
    }
}

void FrameCadastroNotaFiscal::Tentar(PanelJson& formulario, const std::function<void(void)>& acao)
{
    try {
        acao();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, &formulario);
    }
}

wxString FrameCadastroNotaFiscal::LerId(PanelJson& formulario, const char* lookup)
{
    try {
        return TextoDoJson(formulario.LerCampo(Json::json_pointer(lookup)).at("id"));
    }
    catch (const ERPException&) {
        return wxString(); // requerido, e ainda vazio
    }
}

void FrameCadastroNotaFiscal::Preencher(PanelJson& formulario, const Json& no, const ClassNotaFiscal::Valores& valores)
{
    const wxWindowUpdateLocker bloqueio(&formulario);
    for (const auto& valor : valores) {
        const Json* do_campo = &no;
        for (Json::json_pointer resto = valor.first; !resto.empty();) { // "/icms/origem" fica em campos.icms.campos.origem
            const std::string caminho = resto.to_string();
            const std::string nome = caminho.substr(1, caminho.find('/', 1) - 1);
            do_campo = &do_campo->at("campos").at(nome);
            resto = Json::json_pointer(caminho.substr(nome.length() + 1));
        }
        const bool lookup = do_campo->contains("banco") && do_campo->at("banco").value("gravar", "") == "lookup";
        formulario.Preencher(valor.first, lookup ? Cadastro().LerLookup(*do_campo, TextoDoJson(valor.second)) : valor.second);
    }
}

void FrameCadastroNotaFiscal::Mostrar(const wxString& id)
{
    FrameCadastro::Tentar([&] {
        if (GetModo() != Modo::Consulta) {
            throw ERPException(L"A tela Notas fiscais está com outra nota aberta para alterar. Grave ou cancele essa antes, e tente de novo.");
        }
        Abrir(id);
    });
}

wxString FrameCadastroNotaFiscal::DaDevolucao(void) const
{
    return GetModo() == Modo::Novo || !TemRegistro() ? wxString() : TextoDoJson(Registro().at("id_devolucao"));
}

void FrameCadastroNotaFiscal::AoMudarModo(void)
{
    AtualizarBotoes();
    if (GetModo() != Modo::Consulta) {
        nota.Esquecer();
        muda_impostos = ClassUsuario(*Database()).Pode("impostos_nota");
    }
    // O formulario e refeito a cada registro.
    PanelJson* formulario = Formulario();
    formulario->SetFuncoesItem({ [this](const Json::json_pointer& lista, Json& item) { PrepararItem(lista, item); },
        [this](const Json::json_pointer& lista, PanelJson& item) { AbrirItem(lista, item); } });
    formulario->AoMudar([this, formulario](const Json::json_pointer& campo) {
        if (campo == Json::json_pointer("/cliente")) {
            Tentar(*formulario, [&] {
                Preencher(*formulario, Cadastro().Estrutura(), nota.DaPessoa(LerId(*formulario, "/cliente")));
                Preencher(*formulario, Cadastro().Estrutura(), ClassNotaFiscal::SemLocal("entrega")); // era de outra pessoa
            });
        }
        else if (campo == Json::json_pointer("/empresa")) {
            Tentar(*formulario, [&] { Preencher(*formulario, Cadastro().Estrutura(), ClassNotaFiscal::SemLocal("retirada")); });
        }
        for (const char* local : { "entrega", "retirada" }) {
            if (campo == Json::json_pointer(std::string("/") + local + "/outro")) {
                Tentar(*formulario, [&] { PreencherLocal(*formulario, local); });
            }
        }
        Recalcular(*formulario, campo);
    });
    if (!DaDevolucao().empty()) { // o resto vem da devolucao, e so muda nela
        for (const char* campo : { "/modelo", "/empresa", "/natureza", "/cliente", "/presenca", "/consumidor_final", "/totais/desconto_nota", "/totais/outras_nota",
                "/transporte/frete_nota", "/transporte/seguro_nota" }) {
            formulario->Bloquear(Json::json_pointer(campo));
        }
        for (const char* lista : { "/itens", "/pagamentos", "/referencias" }) {
            formulario->BloquearLista(Json::json_pointer(lista));
        }
    }
}

// Ao marcar que a entrega ou a retirada e em outro endereco: quem recebe e o cliente, e quem entrega e a
// empresa, ate que se diga outro. O endereco pode ser um dos outros que eles tem no cadastro.
void FrameCadastroNotaFiscal::PreencherLocal(PanelJson& formulario, const std::string& local)
{
    const auto caminho = [&](const char* campo) { return Json::json_pointer("/" + local + "/" + campo); };
    const auto vazio = [&](const char* campo) { return TextoDoJson(formulario.LerCampo(caminho(campo))).empty(); };
    if (formulario.LerCampo(caminho("outro")) != true || !vazio("rua")) {
        return; // desmarcou, ou marcou de novo com o que ja tinha
    }
    const wxString pessoa = LerId(formulario, local == "entrega" ? "/cliente" : "/empresa");
    if (pessoa.empty()) {
        return;
    }
    ClassNotaFiscal::Valores valores;
    if (vazio("nome") && vazio("cpf_cnpj")) {
        for (const auto& valor : nota.DaPessoa(pessoa)) {
            const std::string campo = valor.first.back();
            if (campo == "nome" || campo == "cpf_cnpj") {
                valores.push_back({ caminho(campo.c_str()), valor.second });
            }
        }
    }
    const auto enderecos = nota.OutrosEnderecos(pessoa, local);
    int escolhido = enderecos.size() == 1 ? 0 : -1;
    if (enderecos.size() > 1) {
        wxArrayString opcoes;
        for (const auto& endereco : enderecos) {
            opcoes.push_back(endereco.first);
        }
        escolhido = wxGetSingleChoiceIndex(L"Escolha um dos outros endereços do cadastro, ou cancele para digitar.",
            local == "entrega" ? L"Endereço de entrega" : L"Endereço de retirada", opcoes, &formulario);
    }
    if (escolhido >= 0) {
        const ClassNotaFiscal::Valores& endereco = enderecos[escolhido].second;
        valores.insert(valores.end(), endereco.begin(), endereco.end());
    }
    Preencher(formulario, Cadastro().Estrutura(), valores);
}

// Os totais, os impostos e a parte de cada item no que e da nota toda, sem esperar o Gravar.
void FrameCadastroNotaFiscal::Recalcular(PanelJson& formulario, const Json::json_pointer& campo)
{
    static const std::vector<std::pair<Json::json_pointer, const char*>> DA_NOTA = { // e o campo dele nos itens
        { Json::json_pointer("/totais/desconto_nota"), "desconto" }, { Json::json_pointer("/totais/outras_nota"), "outras" },
        { Json::json_pointer("/transporte/frete_nota"), "frete" }, { Json::json_pointer("/transporte/seguro_nota"), "seguro" } };
    static const std::vector<Json::json_pointer> DOS_IMPOSTOS = { ITENS, Json::json_pointer("/empresa"), Json::json_pointer("/natureza"),
        Json::json_pointer("/cliente"), Json::json_pointer("/modelo"), Json::json_pointer("/data_emissao"), Json::json_pointer("/presenca"),
        Json::json_pointer("/consumidor_final"), Json::json_pointer("/destinatario/indicador_ie"),
        Json::json_pointer("/destinatario/municipio"), Json::json_pointer("/entrega/outro"), Json::json_pointer("/entrega/municipio"),
        Json::json_pointer("/transporte/mod_frete"), Json::json_pointer("/referencias") };
    const auto da_nota = std::find_if(DA_NOTA.begin(), DA_NOTA.end(), [&](const auto& par) { return par.first == campo; });
    if (da_nota == DA_NOTA.end() && std::find(DOS_IMPOSTOS.begin(), DOS_IMPOSTOS.end(), campo) == DOS_IMPOSTOS.end()) {
        return;
    }
    Json tela = formulario.LerTela();
    if (da_nota != DA_NOTA.end() && TextoDoJson(tela.at(campo)).empty()) {
        try {
            formulario.LerCampo(campo);
        }
        catch (const ERPException&) {
            return; // no meio da digitacao
        }
        for (Json& item : tela["itens"]) { // apagou: a parte que ele tinha dado a cada item sai junto
            item[da_nota->second] = nullptr;
        }
    }
    if (campo == Json::json_pointer("/empresa")) { // o preco continua o mesmo, e a empresa nova diz se tem o IBS e a CBS
        for (Json& item : tela["itens"]) {
            if (TextoDoJson(item.at("preco_final")).empty()) {
                item["preco_final"] = item.at("valor_unitario");
            }
        }
    }
    Tentar(formulario, [&] {
        nota.Calcular(tela);
        formulario.AtualizarItens(ITENS, tela["itens"]);
        formulario.PreencherTela(tela);
    });
}

void FrameCadastroNotaFiscal::MostrarAvisos(wxWindow* janela)
{
    wxString texto;
    for (const wxString& aviso : nota.Avisos()) {
        texto += (texto.empty() ? "" : "\n\n") + aviso;
    }
    if (!texto.empty()) {
        wxMessageBox(texto, L"Faltou para calcular os impostos", wxOK | wxICON_WARNING, janela);
    }
}

// ---- Itens

// O regime da empresa diz se a tela do item mostra o CST ou o CSOSN.
void FrameCadastroNotaFiscal::PrepararItem(const Json::json_pointer& lista, Json& item)
{
    if (lista != ITENS) {
        return;
    }
    PorNomesAlterados(item);
    item["grupo_simples"] = TextoDoJson(item.at("reforma").at("cAtivSN")).empty() ? "" : "S";
    item["preco_com_impostos"] = TextoDoJson(item.at("preco_final")).empty() ? "" : "S";
    if (GetModo() == Modo::Consulta) { // o que foi gravado vale mais que o cadastro da empresa, que pode ter mudado
        const Json& icms = item.at("icms");
        if (!TextoDoJson(icms.at("cst")).empty() || !TextoDoJson(icms.at("csosn")).empty()) {
            item["regime"] = TextoDoJson(icms.at("csosn")).empty() ? "N" : "S";
            return;
        }
    }
    const wxString empresa = LerId(*Formulario(), "/empresa");
    if (empresa.empty()) {
        throw ERPException(L"Escolha antes a empresa. O regime dela diz se o item usa CST ou CSOSN.");
    }
    item["regime"] = nota.Regime(empresa);
    item["preco_com_impostos"] = nota.PrecoComImpostos(empresa) ? "S" : "";
}

void FrameCadastroNotaFiscal::AbrirItem(const Json::json_pointer& lista, PanelJson& formulario)
{
    if (lista != ITENS) {
        return;
    }
    const Json item = formulario.LerTela();
    DestacarAlterados(formulario, item);
    formulario.AoMudar([this, &formulario](const Json::json_pointer& campo) { AoMudarItem(formulario, campo); });
    formulario.AoSair([this, &formulario](const Json::json_pointer& campo) {
        if (GetModo() != Modo::Consulta && ClassImposto::EhImposto(campo)) {
            formulario.CallAfter([this, &formulario, campo] { AoSairDoImposto(formulario, campo); });
        }
    });
    bool complementar = false; // so nela a pessoa digita o total, com a quantidade zerada
    Tentar(formulario, [&] { complementar = ClassComplemento::EhComplementar(*Database(), Formulario()->LerTela()); });
    if (!complementar) {
        formulario.Bloquear(Json::json_pointer("/valor_total"));
    }
    if (!DaDevolucao().empty()) {
        for (const char* campo : { "/produto", "/unidade", "/quantidade", "/preco_final", "/valor_unitario", "/compoe_total", "/desconto", "/frete", "/seguro", "/outras", "/ref_chave",
                "/ref_item" }) {
            formulario.Bloquear(Json::json_pointer(campo));
        }
        formulario.BloquearLista(Json::json_pointer("/lotes"));
    }
    if (!muda_impostos && GetModo() != Modo::Consulta) {
        for (const char* grupo : { "icms", "ipi", "pis", "cofins", "reforma" }) {
            for (const auto& campo : item.at(grupo).items()) {
                formulario.Bloquear(Json::json_pointer(std::string("/") + grupo + "/" + campo.key()));
            }
        }
        formulario.Bloquear(Json::json_pointer("/cfop"));
    }
}

void FrameCadastroNotaFiscal::PorNomesAlterados(Json& item)
{
    std::vector<std::pair<wxString, wxString>> abas; // e os campos de cada uma
    const Json& campos = Cadastro().Estrutura().at("campos").at("itens").at("campos");
    for (const std::string& nome : ClassImposto::LerAlterados(item)) {
        const size_t ponto = nome.find('.');
        const Json& no = campos.at(nome.substr(0, ponto));
        const wxString aba = ponto == std::string::npos ? wxString() : TextoDoAtributo(no, "caption");
        const wxString campo = TextoDoAtributo(ponto == std::string::npos ? no : no.at("campos").at(nome.substr(ponto + 1)), "caption");
        if (abas.empty() || abas.back().first != aba) {
            abas.push_back({ aba, campo });
        }
        else {
            abas.back().second += ", " + campo;
        }
    }
    wxString texto;
    for (const auto& aba : abas) {
        texto += (texto.empty() ? "" : "; ") + (aba.first.empty() ? wxString() : aba.first + ": ") + aba.second;
    }
    item["a_mao"] = texto.utf8_string();
}

void FrameCadastroNotaFiscal::DestacarAlterados(PanelJson& formulario, const Json& item)
{
    const ClassImposto::Alterados alterados = ClassImposto::LerAlterados(item);
    formulario.Destacar([&](const Json::json_pointer& campo) { return alterados.count(ClassImposto::NomeDoCampo(campo)) > 0; });
}

static bool Vazio(const Json& valor)
{
    return TextoDoJson(valor.is_object() ? valor.at("id") : valor).empty();
}

void FrameCadastroNotaFiscal::AoMudarItem(PanelJson& formulario, const Json::json_pointer& campo)
{
    const bool produto = campo == Json::json_pointer("/produto");
    Tentar(formulario, [&] {
        if (produto) {
            Preencher(formulario, Cadastro().Estrutura().at("campos").at("itens"), nota.DoProduto(LerId(formulario, "/produto")));
        }
        Json item = formulario.LerTela();
        const Json digitado = item.at(campo);
        ClassImposto::Alterados alterados = ClassImposto::LerAlterados(item);
        if (produto) {
            alterados.clear();
        }
        else if (ClassImposto::EhImposto(campo)) {
            if (Vazio(digitado)) { // volta a ser calculado, quando sair do campo
                alterados.erase(ClassImposto::NomeDoCampo(campo));
            }
            else {
                alterados.insert(ClassImposto::NomeDoCampo(campo));
            }
        }
        ClassImposto::PorAlterados(item, alterados);
        const std::string nome = campo.back();
        if (DaDevolucao().empty() && (produto || nome == "cst" || nome == "csosn" || nome == "cclasstrib")) { // as aliquotas eram dos outros
            ClassImposto::Esvaziar(item);
        }
        if (campo == Json::json_pointer("/valor_unitario")) { // vale o que foi digitado por ultimo
            item["preco_final"] = nullptr;
        }
        else if (campo == Json::json_pointer("/preco_final") && Vazio(digitado)) {
            item["valor_unitario"] = nullptr;
        }
        nota.CalcularItem(Formulario()->LerTela(), item);
        if (campo != Json::json_pointer("/valor_total") || Decimal::DoJson(item.at("quantidade")).Sinal() == 0) { // com quantidade, ele e calculado
            item[campo] = digitado; // enquanto digita, o campo fica como esta
        }
        PorNomesAlterados(item);
        formulario.PreencherTela(item);
        DestacarAlterados(formulario, item);
        if (produto && !Vazio(digitado)) {
            MostrarAvisos(&formulario);
        }
    });
}

// O que a pessoa apagou, ou deixou igual ao calculado, volta a acompanhar o calculo.
void FrameCadastroNotaFiscal::AoSairDoImposto(PanelJson& formulario, const Json::json_pointer& campo)
{
    if (!DaDevolucao().empty()) { // nada e calculado
        return;
    }
    const Json item = formulario.LerTela();
    ClassImposto::Alterados alterados = ClassImposto::LerAlterados(item);
    const bool alterado = alterados.erase(ClassImposto::NomeDoCampo(campo)) > 0;
    if (!alterado && !Vazio(item.at(campo))) {
        return;
    }
    Tentar(formulario, [&] {
        Json calculado = item;
        ClassImposto::PorAlterados(calculado, alterados);
        nota.CalcularItem(Formulario()->LerTela(), calculado);
        if (!alterado || calculado.at(campo) == item.at(campo) || TextoDoJson(calculado.at(campo)) == TextoDoJson(item.at(campo))) {
            PorNomesAlterados(calculado);
            formulario.PreencherTela(calculado);
            DestacarAlterados(formulario, calculado);
        }
    });
}

// ---- Gravar e excluir

void FrameCadastroNotaFiscal::AntesDeEditar(const Json& registro)
{
    nota.ConferirSituacao(Cadastro().Chave(registro), "alterada");
}

void FrameCadastroNotaFiscal::AntesDeExcluir(const Json& registro)
{
    const wxString chave = Cadastro().Chave(registro);
    nota.ConferirExclusao(chave);
    const wxString numero = nota.NumeroSemUso(chave);
    if (numero.empty()) {
        return;
    }
    const wxString uf = ClassSefaz::LerUF(*Database(), TextoDoJson(registro.at("empresa").at("id")));
    const wxDateTime prazo = ClassInutilizacao::Prazo(TextoDoJson(registro.at("data_emissao")));
    wxMessageBox(wxString::Format(L"Esta nota já tem o número %s, que vai ficar sem uso se ela for excluída.\n\n", numero) + (ClassInutilizacao::Dispensa(*Database(), uf) ?
        wxString(L"Depois de excluir, registre o motivo em Operações > Fiscais > Inutilização de números.") :
        wxString::Format(L"Em produção, a Sefaz de %s precisa ser avisada%s. Depois de excluir, envie o pedido em Operações > Fiscais > "
            L"Inutilização de números.", uf, prazo.IsValid() ? L" até " + prazo.Format("%d/%m/%Y") : wxString())), "Excluir", wxOK | wxICON_WARNING, this);
}

void FrameCadastroNotaFiscal::AoExcluir(const Json& registro)
{
    ClassNotaDevolucao(*Database()).NotaExcluida(Cadastro().Chave(registro));
    nota.DevolverNumero(Cadastro().Chave(registro));
    nota.SoltarAnterior(Cadastro().Chave(registro));
}

void FrameCadastroNotaFiscal::AntesDeGravar(Json& registro)
{
    if (TextoDoJson(registro.at("empresa").at("id")).empty()) {
        throw CampoException(L"Preencha o campo \"Empresa\".", "/empresa");
    }
    if (GetModo() == Modo::Edicao) {
        nota.ConferirSituacao(Cadastro().Chave(registro), "alterada"); // pode ter sido enviada por outra pessoa
    }
    nota.Esquecer();
    nota.Calcular(registro);
    nota.Conferir(registro);
}

void FrameCadastroNotaFiscal::Gravar(void)
{
    FrameCadastro::Gravar();
    MostrarAvisos(this);
}

// ---- Emissao e o que vem depois

void FrameCadastroNotaFiscal::AtualizarBotoes(void)
{
    const bool consulta = GetModo() == Modo::Consulta && TemRegistro();
    const wxString situacao = consulta ? TextoDoJson(Registro().at("situacao")) : wxString();
    const bool autorizada = situacao == "A" || situacao == "C";
    m_btnEmitir->SetLabel(situacao == "T" ? "Trans&mitir" : "E&mitir");
    m_btnEmitir->Enable((situacao == "R" || situacao == "J" || situacao == "E" || situacao == "T") && ClassUsuario(*Database()).Pode("emitir_nota"));
    m_btnDanfe->Enable(autorizada || situacao == "T");
    m_btnEmail->Enable(autorizada);
    m_btnMais->Enable(consulta && (situacao == "J" || situacao == "R" || !TextoDoJson(Registro().at("autorizacao").at("chave")).empty())); // ja foi enviada, ou pode sair em contingencia
    MostrarPendentes();
}

void FrameCadastroNotaFiscal::MostrarPendentes(void)
{
    const ClassEmissorNFe::Alerta alerta = GetModo() == Modo::Consulta ? ClassEmissorNFe::Avisar(*Database()) : ClassEmissorNFe::Alerta();
    if (!alerta.texto.empty() && ClassUsuario(*Database()).Pode("emitir_nota")) {
        m_aviso->ShowMessage(alerta.texto, alerta.vencida ? wxICON_ERROR : wxICON_WARNING);
    }
    else if (m_aviso->IsShown()) {
        m_aviso->Dismiss();
    }
    const size_t duvidas = GetModo() == Modo::Consulta ? ClassEmissorNFe::PorConferir(*Database()).size() : 0;
    if (duvidas && ClassUsuario(*Database()).Pode("emitir_nota")) {
        m_avisoConferir->ShowMessage((duvidas == 1 ? wxString(L"Há 1 nota que ficou sem resposta, e foi emitida outra no lugar. ") :
            wxString::Format(L"Há %zu notas que ficaram sem resposta, e foram emitidas outras no lugar. ", duvidas)) +
            L"Confira logo: se a Sefaz autorizou, é preciso cancelar, e o prazo é curto.", wxICON_WARNING);
    }
    else if (m_avisoConferir->IsShown()) {
        m_avisoConferir->Dismiss();
    }
}

wxString FrameCadastroNotaFiscal::PrazoAgora(void) const
{
    const wxString uf = ClassSefaz::LerUF(*Database(), TextoDoJson(Registro().at("empresa").at("id")));
    wxString fuso;
    return ClassNFCe::PrazoNaTela(ClassNFCe::Prazo(uf, ClassNFe::Agora(uf, fuso).FormatISOCombined(' ')));
}

void FrameCadastroNotaFiscal::VerContingencia(void)
{
    FrameContingencia dialogo(this, Database(), GetModo() == Modo::Consulta);
    const int resposta = dialogo.ShowModal();
    if (resposta == wxID_OPEN) {
        Abrir(dialogo.Escolhida());
    }
    else if (GetModo() == Modo::Consulta) {
        if (TemRegistro()) { // ela pode ter sido transmitida
            Recarregar();
        }
        else {
            MostrarPendentes();
        }
    }
}

void FrameCadastroNotaFiscal::AvisarNumeros(void)
{
    ClassInutilizacao::Alerta alerta;
    try {
        if (ClassUsuario(*Database()).Pode("inutilizacao")) {
            alerta = ClassInutilizacao::Avisar(*Database());
        }
    }
    catch (const ERPException& e) { // as notas continuam funcionando
        alerta.texto = L"Não foi possível conferir os números sem uso. " + e.Mensagem();
    }
    empresa_do_aviso = alerta.empresa;
    if (!alerta.texto.empty()) {
        m_avisoNumeros->ShowMessage(alerta.texto, wxICON_WARNING);
    }
    else if (m_avisoNumeros->IsShown()) {
        m_avisoNumeros->Dismiss();
    }
}

void FrameCadastroNotaFiscal::MostrarMais(void)
{
    using Tipo = ClassEventoNFe::Tipo;
    const wxString chave = Cadastro().Chave(Registro()), situacao = TextoDoJson(Registro().at("situacao"));
    const bool pode = situacao == "A" && ClassUsuario(*Database()).Pode("cancelar_nota");
    const auto tem = [&](Tipo tipo) { return !ClassEventoNFe::LerXML(*Database(), chave, tipo).xml.empty(); };
    const bool nfce = TextoDoJson(Registro().at("modelo")) == "65", emite = ClassUsuario(*Database()).Pode("emitir_nota");
    const size_t pendentes = ClassEmissorNFe::Pendentes(*Database()).size(), duvidas = ClassEmissorNFe::PorConferir(*Database()).size();
    const wxString forma = TextoDoJson(Registro().at("autorizacao").at("forma_emissao"));
    wxMenu menu;
    menu.Append(ID_SemSefaz, L"Emitir em con&tingência...")->Enable(emite && (situacao == "R" || situacao == "J" ||
        (situacao == "E" && forma != "6" && forma != "7")) && forma != "9");
    menu.Append(ID_Contingencia, L"Ver as notas em cont&ingência...")->Enable(emite);
    menu.Append(ID_Transmitir, wxString::Format(L"T&ransmitir as notas em contingência (%zu)", pendentes))->Enable(emite && pendentes > 0);
    menu.Append(ID_Conferir, wxString::Format(L"C&onferir as notas sem resposta (%zu)", duvidas))->Enable(emite && duvidas > 0);
    menu.AppendSeparator();
    menu.Append(ID_Corrigir, L"Fazer carta de &correção...")->Enable(pode && !nfce);
    menu.Append(ID_Complementar, L"Fazer nota com&plementar...")->Enable(situacao == "A" && !ClassComplemento::EhComplementar(*Database(), Registro()));
    menu.Append(ID_Cancelar, "Cancelar a &nota...")->Enable(pode);
    menu.AppendSeparator();
    menu.Append(ID_VerCarta, L"&Ver a carta de correção")->Enable(tem(Tipo::Correcao));
    menu.Append(ID_VerCancelamento, "Ver o canc&elamento")->Enable(tem(Tipo::Cancelamento));
    menu.AppendSeparator();
    menu.Append(ID_XML, "&Salvar XML...")->Enable(!TextoDoJson(Registro().at("autorizacao").at("chave")).empty());
    menu.Append(ID_Comunicacao, L"Com&unicação com a Sefaz");
    switch (GetPopupMenuSelectionFromUser(menu, ScreenToClient(m_btnMais->ClientToScreen(wxPoint(0, m_btnMais->GetSize().y))))) {
    case ID_SemSefaz: EmitirSemSefaz(); break;
    case ID_Contingencia: VerContingencia(); break;
    case ID_Transmitir: Transmitir(); break;
    case ID_Conferir: Conferir(); break;
    case ID_Corrigir: EnviarEvento(Tipo::Correcao); break;
    case ID_Complementar: Complementar(); break;
    case ID_Cancelar: EnviarEvento(Tipo::Cancelamento); break;
    case ID_VerCarta: MostrarEvento(Tipo::Correcao); break;
    case ID_VerCancelamento: MostrarEvento(Tipo::Cancelamento); break;
    case ID_XML: SalvarXML(); break;
    case ID_Comunicacao: FrameComunicacao(this, Database(), wxString(), chave).ShowModal(); break;
    }
}

ClassSefaz::Executor FrameCadastroNotaFiscal::Esperar(wxWindow* janela, const wxString& texto)
{
    return [janela, texto](const std::function<void(void)>& tarefa) { FrameEspera::Esperar(janela, texto, tarefa); };
}

void FrameCadastroNotaFiscal::Emitir(void)
{
    const wxString chave = Cadastro().Chave(Registro()), situacao = TextoDoJson(Registro().at("situacao")),
        cliente = TextoDoJson(Registro().at("destinatario").at("nome"));
    const bool nfce = TextoDoJson(Registro().at("modelo")) == "65";
    if ((situacao == "R" || situacao == "J") && wxMessageBox(wxString::Format(L"Emitir a %s%s, no valor de R$ %s?\n\n"
            L"É uma nota de teste, em homologação, sem valor fiscal. Depois de autorizada, ela não pode mais ser alterada.", nfce ? "NFC-e" : "nota",
            cliente.empty() ? wxString() : " para " + cliente, FormatarNumero(TextoDoJson(Registro().at("totais").at("v_total")), 2)) + (DaDevolucao().empty() ? wxString() :
            wxString::Format(L"\n\nQuando a Sefaz autorizar, a devolução de compra %s é efetivada: a mercadoria sai do estoque e, se ela acerta o financeiro, ele também muda. Isso vale também em homologação.",
                DaDevolucao())), "Emitir", wxYES_NO | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    const ClassEmissorNFe::Resultado resultado = ClassEmissorNFe(*Database(), Esperar(this, "Esperando a resposta da Sefaz...")).Emitir(chave);
    Recarregar();
    if (nfce && resultado.sem_sefaz && situacao != "T" && TextoDoJson(Registro().at("autorizacao").at("forma_emissao")) != "9") {
        if (wxMessageBox(resultado.mensagem + L"\n\nEmitir em contingência? A nota é impressa e entregue ao cliente agora, e transmitida depois. O prazo vai até " +
                PrazoAgora() + ".", "Emitir", wxYES_NO | wxICON_WARNING, this) == wxYES) {
            SairSemSefaz(L"Sem resposta da Sefaz ao tentar emitir a nota");
        }
        return;
    }
    const wxString forma = TextoDoJson(Registro().at("autorizacao").at("forma_emissao")), agora = TextoDoJson(Registro().at("situacao"));
    if (!nfce && resultado.sem_sefaz && !(agora == "E" && (forma == "6" || forma == "7"))) {
        OferecerSVC(resultado.mensagem);
        return;
    }
    wxMessageBox(resultado.mensagem, "Emitir", wxOK | (resultado.autorizada ? wxICON_INFORMATION : wxICON_WARNING), this);
    if (nfce && resultado.autorizada && situacao != "T") { // o cliente esta esperando
        MostrarDanfe();
    }
}

void FrameCadastroNotaFiscal::OferecerSVC(const wxString& falha)
{
    const ClassEmissorNFe::SVC svc = ClassEmissorNFe(*Database(), Esperar(this, L"Consultando a contingência...")).ConsultarSVC(Cadastro().Chave(Registro()));
    const wxString antes = falha.empty() ? wxString() : falha + "\n\n";
    if (!svc.ativa) {
        wxMessageBox(antes + L"A contingência da NF-e, pela " + svc.nome + L", não está ligada. É a Sefaz do estado que liga, quando fica fora do ar. Até lá, "
            L"é preciso esperar e tentar de novo.\n\n" + svc.nome + ": " + svc.texto, "Emitir", wxOK | wxICON_WARNING, this);
        return;
    }
    if (falha.empty()) {
        wxString motivo;
        FrameTexto(this, L"Emitir em contingência", L"A Sefaz do estado ligou a contingência, pela " + svc.nome + L". A nota é autorizada na hora, e não precisa "
            L"ser enviada de novo depois.\n\nEscreva o motivo, como a Sefaz do estado fora do ar. Ele vai na nota.", L"Sefaz do estado fora do ar",
            L"&Emitir em contingência", 15, 255, [&](wxWindow*, const wxString& texto) {
                motivo = texto;
                return true;
            }).ShowModal();
        if (!motivo.empty()) {
            EmitirNaSVC(motivo);
        }
        return;
    }
    const bool enviada = TextoDoJson(Registro().at("situacao")) == "E";
    if (wxMessageBox(antes + L"A contingência, pela " + svc.nome + L", está ligada. Emitir por ela? A nota é autorizada na hora." + (enviada ?
            L"\n\nComo esta nota pode ter chegado na Sefaz, o ERP emite uma cópia, com outro número. Depois, quando a Sefaz voltar, ele confere esta e "
            L"cancela, se for preciso." : L""), "Emitir", wxYES_NO | wxICON_WARNING, this) == wxYES) {
        EmitirNaSVC(L"Sem resposta da Sefaz ao tentar emitir a nota");
    }
}

void FrameCadastroNotaFiscal::EmitirNaSVC(const wxString& motivo)
{
    const ClassEmissorNFe::Resultado resultado = ClassEmissorNFe(*Database(), Esperar(this, L"Esperando a resposta da contingência...")).EmitirNaSVC(
        Cadastro().Chave(Registro()), motivo);
    Abrir(resultado.nota);
    wxMessageBox(resultado.mensagem, L"Emitir em contingência", wxOK | (resultado.autorizada ? wxICON_INFORMATION : wxICON_WARNING), this);
}

void FrameCadastroNotaFiscal::Conferir(void)
{
    const ClassEmissorNFe::Resultado resultado = ClassEmissorNFe(*Database(), Esperar(this, "Conferindo as notas...")).Conferir();
    if (TemRegistro()) {
        Recarregar();
    }
    else {
        MostrarPendentes();
    }
    wxMessageBox(resultado.mensagem, "Conferir", wxOK | (resultado.autorizada ? wxICON_INFORMATION : wxICON_WARNING), this);
}

void FrameCadastroNotaFiscal::EmitirSemSefaz(void)
{
    if (TextoDoJson(Registro().at("modelo")) != "65") {
        if (TextoDoJson(Registro().at("situacao")) == "E") {
            Emitir(); // consulta antes, e oferece a contingencia se a Sefaz continuar sem responder
        }
        else {
            OferecerSVC(wxString());
        }
        return;
    }
    wxString motivo;
    FrameTexto(this, L"Emitir em contingência", L"Escreva o motivo, como a falta de internet na loja. Ele vai para a Sefaz.\n\nA nota é impressa e "
        L"entregue ao cliente sem a autorização. Transmita assim que a conexão voltar. O prazo vai até " + PrazoAgora() + ".",
        wxString(), L"&Emitir em contingência", 15, 255, [&](wxWindow*, const wxString& texto) {
            motivo = texto;
            return true;
        }).ShowModal();
    if (!motivo.empty()) {
        SairSemSefaz(motivo);
    }
}

void FrameCadastroNotaFiscal::SairSemSefaz(const wxString& motivo)
{
    const wxString emitida = ClassEmissorNFe(*Database()).EmitirSemSefaz(Cadastro().Chave(Registro()), motivo);
    Abrir(emitida); // outra, se a primeira tinha sido enviada
    MostrarDanfe();
}

void FrameCadastroNotaFiscal::Transmitir(void)
{
    const ClassEmissorNFe::Resultado resultado = ClassEmissorNFe(*Database(), Esperar(this, "Transmitindo as notas...")).Transmitir();
    if (TemRegistro()) {
        Recarregar();
    }
    else {
        MostrarPendentes();
    }
    wxMessageBox(resultado.mensagem, "Transmitir", wxOK | (resultado.autorizada ? wxICON_INFORMATION : wxICON_WARNING), this);
}

// A nota nova abre na tela para conferir, e so e gravada no Gravar.
void FrameCadastroNotaFiscal::Complementar(void)
{
    const ClassComplemento complemento(*Database());
    complemento.ConferirOriginal(Registro());
    Json nova;
    const bool criada = FrameComplemento(this, Registro(), ClassUsuario(*Database()).Pode("impostos_nota"),
        [&](ClassComplemento::Tipo tipo, const std::vector<Decimal>& digitado) {
            nova = complemento.Criar(Cadastro().Novo(), Registro(), tipo, digitado);
        }).ShowModal() == wxID_OK;
    if (criada) {
        proxima = nova;
        Incluir();
        proxima = nullptr;
    }
}

void FrameCadastroNotaFiscal::SalvarXML(void)
{
    const ClassEmissorNFe::Arquivo arquivo = ClassEmissorNFe::LerXML(*Database(), Cadastro().Chave(Registro()));
    wxFileDialog dialogo(this, "Salvar XML", wxEmptyString, arquivo.nome, "Arquivo XML (*.xml)|*.xml", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialogo.ShowModal() == wxID_OK) {
        SalvarArquivo(dialogo.GetPath(), arquivo.xml);
    }
}

void FrameCadastroNotaFiscal::MostrarDanfe(void)
{
    FrameImpressao(this, ClassDocumentoNFe(*Database(), Cadastro().Chave(Registro())).Danfe(),
        TextoDoJson(Registro().at("autorizacao").at("chave")) + "-danfe.pdf").ShowModal();
}

void FrameCadastroNotaFiscal::MostrarEvento(ClassEventoNFe::Tipo tipo)
{
    FrameImpressao(this, ClassDocumentoNFe(*Database(), Cadastro().Chave(Registro())).Evento(tipo),
        TextoDoJson(Registro().at("autorizacao").at("chave")) + (tipo == ClassEventoNFe::Tipo::Correcao ? "-carta-de-correcao.pdf" : "-cancelamento.pdf")).ShowModal();
}

void FrameCadastroNotaFiscal::EnviarEvento(ClassEventoNFe::Tipo tipo)
{
    const wxString chave = Cadastro().Chave(Registro());
    const bool cancelar = tipo == ClassEventoNFe::Tipo::Cancelamento;
    const DataSet dados = Database()->Execute("SELECT ts_autorizacao FROM nota_fiscal WHERE id = " + Database()->Escapar(chave));
    wxDateTime autorizada;
    const bool sabe = !dados.linhas.empty() && autorizada.ParseISOCombined(dados.linhas[0][0].Left(19), ' ');
    const bool nfce = TextoDoJson(Registro().at("modelo")) == "65";
    wxString explicacao;
    if (cancelar) {
        explicacao = L"Escreva o motivo do cancelamento. Ele vai para a Sefaz. Depois de cancelada, a nota não volta a valer.\n\nO prazo normal é de " +
            wxString(nfce ? "30 minutos" : "24 horas") + L" depois da autorização, e só se a mercadoria não saiu.";
        if (sabe && wxDateTime::Now() - autorizada > (nfce ? wxTimeSpan::Minutes(30) : wxTimeSpan::Hours(24))) {
            explicacao += wxString::Format(L" Esta foi autorizada em %s, e a Sefaz pode recusar.", autorizada.Format(L"%d/%m/%Y às %H:%M"));
        }
    }
    else {
        explicacao = L"Escreva o que está errado na nota e como é o certo. A carta não pode corrigir valores e quantidades, trocar quem vende ou quem "
            L"compra, nem mudar a data.\n\nUma carta nova substitui a anterior: o texto dela já vem aqui, e o que ainda vale precisa continuar.";
    }
    if (cancelar && !DaDevolucao().empty()) {
        explicacao += wxString::Format(L"\n\nA devolução de compra %s é desfeita junto: a mercadoria volta ao estoque, e o financeiro, ao que era.", DaDevolucao());
    }
    bool mudou = false;
    FrameTexto(this, cancelar ? wxString("Cancelar a nota") : wxString(L"Carta de correção"), explicacao, ClassEventoNFe::UltimoTexto(*Database(), chave, tipo),
        cancelar ? "Cancelar a &nota" : "&Enviar para a Sefaz", ClassEventoNFe::Minimo(), ClassEventoNFe::Maximo(tipo), [&](wxWindow* janela, const wxString& texto) {
            mudou = true;
            const ClassEventoNFe::Resultado resultado = ClassEventoNFe(*Database(), Esperar(janela, "Esperando a resposta da Sefaz...")).Enviar(chave,
                tipo, texto);
            wxMessageBox(resultado.mensagem, cancelar ? wxString("Cancelar a nota") : wxString(L"Carta de correção"),
                wxOK | (resultado.registrado ? wxICON_INFORMATION : wxICON_WARNING), janela);
            return resultado.registrado || Database()->Execute("SELECT 1 FROM nota_fiscal WHERE situacao = 'A' AND id = " +
                Database()->Escapar(chave)).linhas.empty(); // cancelada, nao ha mais o que enviar
        }).ShowModal();
    if (mudou) { // ate o que a Sefaz recusou esta no historico
        Recarregar();
    }
}

void FrameCadastroNotaFiscal::EnviarEmail(void)
{
    const ClassDocumentoNFe documento(*Database(), Cadastro().Chave(Registro()));
    const bool enviado = FrameEmail(this, documento.Email(), [&](wxWindow* janela, const ClassEmail::Mensagem& mensagem) {
        documento.Enviar(mensagem, Esperar(janela, "Enviando o e-mail..."));
    }).ShowModal() == wxID_OK;
    if (enviado) {
        Recarregar();
        wxMessageBox("E-mail enviado.", "Enviar e-mail", wxOK | wxICON_INFORMATION, this);
    }
}
