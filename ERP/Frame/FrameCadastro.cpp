#include "FrameCadastro.h"
#include <wx/artprov.h>
#include <wx/wupdlock.h>
#include "CadastrosLookup.h"
#include "ClassRegistro.h"
#include "ClassUsuario.h"

static const int MARGEM = 4; // dos paineis dos botoes, que ficam alinhados com os campos

FrameCadastro::FrameCadastro(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database)
    : FrameCadastro(parent, database, std::make_unique<ClassCadastro>(layout, *database))
{
}

FrameCadastro::FrameCadastro(wxWindow* parent, std::shared_ptr<ClassDatabase> database,
    std::unique_ptr<ClassCadastro> cadastro)
    : FrameBasico(parent, wxID_ANY, cadastro->Titulo()), database(database), cadastro(std::move(cadastro)),
    estrutura(this->cadastro->Estrutura()), dados(this->cadastro->Vazio()), tem_registro(false)
{
    CriarTela();
}

FrameCadastro::FrameCadastro(wxWindow* parent, const wxString& titulo, const Json& dados, const Json& estrutura)
    : FrameBasico(parent, wxID_ANY, titulo), estrutura(estrutura), dados(dados), tem_registro(!dados.empty())
{
    CriarTela();
}

void FrameCadastro::CriarTela(void)
{
    wxPanel* fundo = new wxPanel(this); // sem ele, o Tab nao passa de um painel para o outro
    m_panelTop = new wxPanel(fundo);
    m_panelClient = new wxPanel(fundo);
    m_panelBottom = new wxPanel(fundo);
    m_panelClient->SetSizer(new wxBoxSizer(wxVERTICAL));

    wxBoxSizer* sizerTop = new wxBoxSizer(wxHORIZONTAL);
    wxBoxSizer* sizerBottom = new wxBoxSizer(wxHORIZONTAL);
    sizerBottom->AddStretchSpacer(); // alinha os botoes a direita
    const auto comIcone = [](wxButton* botao, const wxArtID& icone) {
        botao->SetBitmap(wxArtProvider::GetBitmap(icone, wxART_BUTTON, wxSize(16, 16)));
        botao->SetBitmapPosition(wxLEFT);
        return botao;
    };
    const auto criarBotao = [&](wxPanel* painel, wxSizer* sizer, const wxString& rotulo, const wxArtID& icone) {
        wxButton* botao = comIcone(new wxButton(painel, wxID_ANY, rotulo), icone);
        sizer->Add(botao, 0, wxALL, 4);
        return botao;
    };
    m_btnNovo = criarBotao(m_panelTop, sizerTop, "&Novo", wxART_NEW);
    m_btnEditar = criarBotao(m_panelTop, sizerTop, "&Editar", wxART_EDIT);
    m_btnLocalizar = criarBotao(m_panelTop, sizerTop, "&Localizar", wxART_FIND);
    m_btnExcluir = criarBotao(m_panelTop, sizerTop, "E&xcluir", wxART_DELETE);
    m_btnFechar = criarBotao(m_panelTop, sizerTop, "&Fechar", wxART_QUIT);
    if (cadastro && cadastro->Herda()) {
        m_btnOrigem = comIcone(new wxButton(m_panelBottom, wxID_ANY, L"&Buscar em " + cadastro->TituloOrigem()), wxART_FIND);
        sizerBottom->Insert(0, m_btnOrigem, 0, wxALL, 4);
        m_btnOrigem->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Tentar([this] { BuscarOrigem(); }); });
    }
    m_btnGravar = criarBotao(m_panelBottom, sizerBottom, "&Gravar", wxART_FILE_SAVE);
    m_btnCancelar = criarBotao(m_panelBottom, sizerBottom, "&Cancelar", wxART_UNDO);
    m_panelTop->SetSizer(sizerTop);
    m_panelBottom->SetSizer(sizerBottom);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_panelTop, 0, wxEXPAND | wxALL, MARGEM);
    principal->Add(m_panelClient, 1, wxEXPAND);
    principal->Add(m_panelBottom, 0, wxEXPAND | wxALL, MARGEM);
    fundo->SetSizer(principal);

    m_btnNovo->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Iniciar(Modo::Novo); });
    m_btnEditar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Iniciar(Modo::Edicao); });
    m_btnLocalizar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Executar(&FrameCadastro::Localizar); });
    m_btnExcluir->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Executar(&FrameCadastro::Excluir); });
    m_btnFechar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); });
    m_btnGravar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Executar(&FrameCadastro::Gravar); });
    m_btnCancelar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        const wxWindowUpdateLocker bloqueio(this);
        MontarFormulario(this->dados);
        SetModo(Modo::Consulta);
    });
    Bind(wxEVT_CLOSE_WINDOW, &FrameCadastro::OnFecharJanela, this);

    MontarFormulario(dados);
    SetModo(Modo::Consulta);
    // Conta tambem o painel de cima das tabelas, que so aparece ao editar.
    m_formulario->AjustarJanela(this, FromDIP(wxSize(40, 160 + 4 * MARGEM)));
}

void FrameCadastro::SetDados(const Json& dados, bool tem_registro)
{
    const wxWindowUpdateLocker bloqueio(this);
    MontarFormulario(dados);
    this->dados = dados;
    this->tem_registro = tem_registro;
    SetModo(Modo::Consulta);
}

wxButton* FrameCadastro::AdicionarBotao(const wxString& rotulo, const wxArtID& icone, std::function<void(void)> funcao,
    bool sem_registro)
{
    wxButton* botao = new wxButton(m_panelTop, wxID_ANY, rotulo);
    botao->SetBitmap(wxArtProvider::GetBitmap(icone, wxART_BUTTON, wxSize(16, 16)));
    botao->SetBitmapPosition(wxLEFT);
    wxSizer* sizer = m_panelTop->GetSizer();
    wxButton* seguinte = sem_registro ? m_btnExcluir : m_btnFechar;
    size_t posicao = 0;
    while (sizer->GetItem(posicao)->GetWindow() != seguinte) {
        posicao++;
    }
    sizer->Insert(posicao, botao, 0, wxALL, 4);
    botao->MoveBeforeInTabOrder(seguinte);
    botao->Enable(modo == Modo::Consulta && (tem_registro || sem_registro));
    botao->Bind(wxEVT_BUTTON, [this, funcao](wxCommandEvent&) { Tentar(funcao); });
    botoes.push_back({ botao, sem_registro });
    m_panelTop->Layout();
    return botao;
}

void FrameCadastro::AdicionarPainel(wxWindow* painel, const std::string& campo)
{
    m_painelExtra = painel;
    campo_do_painel = campo;
    m_panelClient->GetSizer()->Add(painel, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    painel->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
        // As mesmas teclas que o PanelJson trata nos campos dele.
        const Json& campos = estrutura.at("campos");
        const auto no = campos.find(campo_do_painel);
        const bool f1 = event.GetKeyCode() == WXK_F1;
        if (f1 && event.GetModifiers() == (wxMOD_CONTROL | wxMOD_SHIFT)) {
            try {
                const wxString tabela = m_formulario->Caminho();
                CopiarTexto((tabela.empty() ? tabela : tabela + ".") + wxString::FromUTF8(campo_do_painel));
            }
            catch (const ERPException& e) {
                wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
            }
        }
        else if (!f1 || event.GetModifiers() != wxMOD_NONE || no == campos.end() ||
            !PanelJson::MostrarAjuda(FindFocus(), { &*no, &estrutura })) {
            event.Skip();
        }
    });
    MontarFormulario(dados); // agora sem o campo e com a altura do que sobrou
    SetModo(Modo::Consulta);
}

void FrameCadastro::MontarFormulario(const Json& dados)
{
    // Cria antes de apagar o anterior: se os dados forem invalidos, a tela nao muda.
    Json do_formulario = dados;
    if (m_painelExtra) {
        do_formulario.erase(campo_do_painel);
    }
    PanelJson* novo = new PanelJson(m_panelClient, GetTitle(), do_formulario, estrutura,
        FuncoesLookup());
    if (database) {
        novo->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\FrameCadastro");
    }
    if (cadastro) {
        novo->SetBuscar([this](const Json& no, const std::string& campo, const wxString& valor) {
            return cadastro->Buscar(no, campo, valor);
        });
        novo->SetLerArquivo([this](const wxString& endereco) { return cadastro->LerArquivo(endereco); });
    }
    if (cadastro && cadastro->Herda()) {
        novo->AoSair([this](const Json::json_pointer& campo) { CallAfter([this, campo] { ConferirDigitado(campo); }); });
    }
    if (m_formulario) {
        novo->SetAba(m_formulario->Aba()); // a pessoa continua na aba em que estava
        m_formulario->Destroy();
    }
    m_formulario = novo;
    if (m_painelExtra) {
        m_formulario->SetMinSize(wxSize(-1, m_formulario->TamanhoFormulario().y + FromDIP(8)));
        m_formulario->MoveBeforeInTabOrder(m_painelExtra);
    }
    m_panelClient->GetSizer()->Insert(0, m_formulario, m_painelExtra ? 0 : 1, wxEXPAND | wxLEFT | wxRIGHT, 4);
    m_panelClient->Layout();
}

PanelJson::FuncoesLookup FrameCadastro::FuncoesLookup(void)
{
    if (!cadastro) {
        return {};
    }
    PanelJson::FuncoesLookup funcoes;
    funcoes.ler = [this](const Json& no, const std::string& campo, const wxString& codigo) {
        return ProcurarLookup(no, campo, codigo);
    };
    funcoes.pesquisar = [this](wxWindow* janela, const Json& no, const wxString& texto, bool mostrar, Json& valor) {
        return PesquisarLookup(janela, no, texto, mostrar, valor);
    };
    funcoes.cadastrar = [this](wxWindow* janela, const Json& no, Json& valor) { return CadastrarLookup(janela, no, valor); };
    return funcoes;
}

static const CadastroLookup& TelasDoLookup(const FrameCadastro::Json& no)
{
    return ProcurarCadastroLookup(wxString::FromUTF8(no.at("banco").value("tabela", "")));
}

ClassCadastro::Filtrado FrameCadastro::FiltroDoLookup(const Json& no)
{
    const auto filtro = no.find("filtro");
    if (filtro == no.end()) {
        return {};
    }
    const std::string campo = filtro->at("campo").get<std::string>();
    const Json& outro = estrutura.at("campos").at(campo);
    Json valor;
    try {
        valor = m_formulario->LerCampo(Json::json_pointer("/" + campo));
    }
    catch (const ERPException&) {
        // Vazio, em um campo requerido.
    }
    const wxString chave = valor.is_object() ? ClassCadastro::ChaveLookup(outro, valor) : wxString();
    if (chave.empty()) {
        throw ERPException(wxString::Format(L"Preencha antes o campo \"%s\".", wxString::FromUTF8(outro.value("caption", campo))));
    }
    return { wxString::FromUTF8(filtro->at("coluna").get<std::string>()), chave };
}

// O que a pessoa le em um campo lookup, como o nome.
static wxString TextoDoLookup(const FrameCadastro::Json& no, const FrameCadastro::Json& valor)
{
    for (const auto& campo : no.at("campos").items()) {
        if (campo.value().value("lookup", "") == "pesquisa") {
            return TextoDoJson(valor.at(campo.key()));
        }
    }
    return ClassCadastro::ChaveLookup(no, valor);
}

void FrameCadastro::ConferirFiltro(const Json& no, const ClassCadastro::Filtrado& filtro, const wxString& chave) const
{
    if (filtro.coluna.empty()) {
        return;
    }
    const Json& banco = no.at("banco");
    const auto nome = [&](const Json& texto) { return database->EscaparNome(wxString::FromUTF8(texto.get<std::string>())); };
    if (!database->Execute("SELECT 1 FROM " + nome(banco.at("tabela")) + " WHERE " + database->EscaparNome(filtro.coluna) + " = " +
            database->Escapar(filtro.valor) + (chave.empty() ? wxString(" AND u_delete IS NULL") : " AND " + nome(banco.at("chave")) + " = " +
                database->Escapar(chave)) + " LIMIT 1").linhas.empty()) {
        return;
    }
    const std::string campo = no.at("filtro").at("campo").get<std::string>();
    const Json& outro = estrutura.at("campos").at(campo);
    const wxString dono = TextoDoLookup(outro, cadastro->LerLookup(outro, filtro.valor)), titulo = TextoDoAtributo(no, "caption"),
        do_campo = TextoDoAtributo(outro, "caption");
    throw ERPException(chave.empty() ?
        wxString::Format(L"%s: ainda não há nenhum cadastrado para \"%s\", que está no campo %s.\n\nCadastre com F2, ou mude o campo %s.", titulo, dono, do_campo, do_campo) :
        wxString::Format(L"%s: \"%s\" existe, mas não é de \"%s\", que está no campo %s.\n\nEscolha outro, ou mude o campo %s.", titulo,
            TextoDoLookup(no, cadastro->LerLookup(no, chave)), dono, do_campo, do_campo));
}

FrameCadastro::Json FrameCadastro::ProcurarLookup(const Json& no, const std::string& campo, const wxString& codigo)
{
    const ClassCadastro::Filtrado filtro = FiltroDoLookup(no);
    const Json valor = cadastro->ProcurarLookup(no, campo, codigo);
    if (filtro.coluna.empty()) {
        return valor;
    }
    try {
        return cadastro->ProcurarLookup(no, campo, codigo, filtro);
    }
    catch (const ERPException&) {
        ConferirFiltro(no, filtro, ClassCadastro::ChaveLookup(no, valor));
        throw;
    }
}

bool FrameCadastro::CadastrarLookup(wxWindow* janela, const Json& no, Json& valor)
{
    const CadastroLookup& telas = TelasDoLookup(no);
    if (!ClassUsuario(*database).Pode(telas.menu)) {
        throw ERPException(wxString::Format(L"Seu usuário não tem acesso ao cadastro do campo \"%s\".",
            wxString::FromUTF8(no.value("caption", ""))));
    }
    const ClassCadastro::Filtrado filtro = FiltroDoLookup(no);
    FrameCadastro* tela = telas.cadastro(janela, database);
    tela->SetInicial(filtro);
    const wxString chave = tela->ShowModal(ClassCadastro::ChaveLookup(no, valor));
    if (chave.empty()) {
        return false;
    }
    ConferirFiltro(no, filtro, chave); // no cadastro da para abrir qualquer um
    valor = cadastro->LerLookup(no, chave);
    return true;
}

wxString FrameCadastro::ShowModal(const wxString& chave)
{
    if (!chave.empty()) {
        Tentar([&] { Abrir(chave); }); // se foi excluido, avisa e abre vazia
    }
    wxGUIEventLoop novo;
    laco = &novo;
    wxString escolhida;
    {
        const wxWindowDisabler bloqueio(this);
        Show();
        if (so_um) {
            Iniciar(Modo::Novo);
        }
        if (!so_um || modo == Modo::Novo) {
            novo.Run();
        }
        escolhida = tem_registro ? cadastro->Chave(dados) : wxString();
    }
    laco = nullptr;
    // So agora: com as outras janelas bloqueadas, o Windows ativaria a de outro programa.
    if (wxWindow* pai = GetParent()) {
        pai->Raise();
    }
    Destroy();
    return escolhida;
}

wxString FrameCadastro::ShowModalNovo(void)
{
    so_um = true;
    return ShowModal(wxEmptyString);
}

bool FrameCadastro::PesquisarLookup(wxWindow* janela, const Json& no, const wxString& texto, bool mostrar, Json& valor)
{
    const std::unique_ptr<FramePesquisa> pesquisa = TelasDoLookup(no).pesquisa(janela, database);
    const ClassCadastro::Filtrado filtro = FiltroDoLookup(no);
    ConferirFiltro(no, filtro, wxString());
    pesquisa->Filtrar(filtro);
    if ((mostrar || !pesquisa->ProcurarUnico(texto)) && pesquisa->ShowModal(texto) != wxID_OK) {
        return false;
    }
    pesquisa->LerEscolhido(); // confere se ele ainda existe
    valor = cadastro->LerLookup(no, pesquisa->Chave());
    return true;
}

void FrameCadastro::AtualizarOpcoes(void)
{
    cadastro->AtualizarOpcoes();
    estrutura = cadastro->Estrutura();
}

void FrameCadastro::Iniciar(Modo modo)
{
    try {
        const wxWindowUpdateLocker bloqueio(this); // destrava antes do catch, para a mensagem
        if (cadastro) {
            AtualizarOpcoes();
        }
        if (cadastro && modo == Modo::Edicao) {
            Json registro = cadastro->Ler(cadastro->Chave(dados));
            AntesDeEditar(registro);
            AoLer(registro);
            MontarFormulario(registro);
            dados = registro;
        }
        SetModo(modo);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameCadastro::SetModo(Modo modo)
{
    const wxWindowUpdateLocker bloqueio(this);
    this->modo = modo;
    const bool consulta = modo == Modo::Consulta;

    m_btnNovo->Enable(consulta);
    m_btnEditar->Enable(consulta && tem_registro);
    m_btnLocalizar->Enable(consulta);
    m_btnExcluir->Enable(consulta && tem_registro);
    m_btnFechar->Enable(consulta);
    for (const auto& botao : botoes) {
        botao.first->Enable(consulta && (tem_registro || botao.second));
    }
    m_btnGravar->Enable(!consulta);
    m_btnCancelar->Enable(!consulta);
    m_panelTop->Enable(consulta); // com todos os botoes desligados, o Tab pararia no painel
    m_panelBottom->Enable(!consulta);
    if (m_btnOrigem) {
        m_btnOrigem->Show(modo == Modo::Novo); // so um registro novo pode aproveitar outro
        m_panelBottom->Layout();
    }
    conferidos.clear();

    if (modo == Modo::Novo && cadastro) {
        Json novo = cadastro->Novo();
        cadastro->PorColuna(novo, inicial);
        AoIniciar(novo);
        if (preencher) {
            preencher(novo);
        }
        MontarFormulario(novo);
        m_formulario->SetAba(0);
    }
    else if (modo == Modo::Novo) {
        m_formulario->Limpar();
    }
    else if (modo == Modo::Edicao && cadastro) {
        m_formulario->Bloquear(cadastro->CampoChave());
    }
    m_formulario->PermitirEdicao(!consulta);
    AoMudarModo();

    // Por ultimo: desabilitar um botao, ou mexer no painel proprio, muda o foco.
    if (consulta) {
        m_btnNovo->SetFocus();
    }
    else if (!m_formulario->FocarPrimeiroCampo() && m_painelExtra) {
        m_painelExtra->SetFocus();
    }
    if (so_um && laco && consulta) {
        laco->Exit();
    }
}

void FrameCadastro::Executar(void (FrameCadastro::* acao)(void))
{
    Tentar([&] {
        (this->*acao)();
        if (modo != Modo::Consulta) {
            SetModo(Modo::Consulta); // gravou
        }
    });
}

bool FrameCadastro::Perguntar(const CampoException& e, const wxString& titulo, const wxString& pergunta)
{
    if (wxMessageBox(e.Mensagem() + "\n\n" + pergunta, titulo, wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES) {
        return true;
    }
    m_formulario->FocarCampo(Json::json_pointer(e.Campo()));
    return false;
}

void FrameCadastro::Tentar(const std::function<void(void)>& acao)
{
    try {
        acao();
    }
    catch (const ExcluidoException& e) {
        if (Perguntar(e, L"Registro excluído", L"Deseja restaurar esse registro? O que foi digitado agora será descartado.")) {
            Tentar([&] { Restaurar(e.Chave()); });
        }
    }
    catch (const ExistenteException& e) {
        if (Perguntar(e, L"Registro existente", e.Aqui() ?
                L"Deseja abrir esse registro? O que foi digitado agora será descartado." :
                L"Deseja usar os dados que já existem? Eles ficam no lugar do que foi digitado agora, e você completa o que falta.")) {
            Tentar([&] { e.Aqui() ? Abrir(e.Chave()) : UsarOrigem(e.Chave()); });
        }
    }
    catch (const AcaoCanceladaException&) {
        // A pessoa ja sabe.
    }
    catch (const CampoException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        m_formulario->FocarCampo(Json::json_pointer(e.Campo()));
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameCadastro::BuscarOrigem(void)
{
    const std::unique_ptr<FramePesquisa> pesquisa = CriarPesquisaOrigem();
    if (!pesquisa) {
        throw ERPException(L"Este cadastro ainda não tem a pesquisa do cadastro de origem.");
    }
    if (pesquisa->ShowModal() == wxID_OK) { // se estiver excluido la, e restaurado ao gravar
        cadastro->ConferirOrigem(pesquisa->Chave());
        UsarOrigem(pesquisa->Chave());
    }
}

void FrameCadastro::UsarOrigem(const wxString& chave)
{
    Json registro = cadastro->LerOrigem(chave);
    const std::vector<Json::json_pointer> proprios = cadastro->CamposProprios();
    for (const Json::json_pointer& campo : proprios) {
        try {
            registro[campo] = m_formulario->LerCampo(campo);
        }
        catch (const ERPException&) {
            // Ainda nao estava completo: fica vazio.
        }
    }
    for (const Json::json_pointer& lista : cadastro->ListasProprias()) {
        registro[lista] = m_formulario->LerCampo(lista);
    }
    AoLer(registro);
    const wxWindowUpdateLocker bloqueio(this);
    MontarFormulario(registro);
    m_formulario->PermitirEdicao(true);
    if (!proprios.empty()) {
        m_formulario->FocarCampo(proprios[0]);
    }
}

void FrameCadastro::ConferirDigitado(const Json::json_pointer& campo)
{
    // So quando a pessoa segue para outro campo: em Cancelar, por exemplo, nao.
    const wxWindow* foco = FindFocus();
    if (modo != Modo::Novo || !foco || !m_formulario->IsDescendant(const_cast<wxWindow*>(foco))) {
        return;
    }
    Json registro = cadastro->Vazio();
    try {
        registro[campo] = m_formulario->LerCampo(campo);
        registro[cadastro->CampoChave()] = m_formulario->LerCampo(cadastro->CampoChave());
    }
    catch (const ERPException&) {
        return; // quem avisa de um valor errado e o Gravar
    }
    if (conferidos[campo.to_string()] == registro[campo]) {
        return; // ja respondeu sobre este
    }
    conferidos[campo.to_string()] = registro[campo];
    Tentar([&] { cadastro->ConferirCampo(registro, campo); });
}

void FrameCadastro::Localizar(void)
{
    const std::unique_ptr<FramePesquisa> pesquisa = CriarPesquisa();
    if (!cadastro || !pesquisa) {
        throw ERPException(L"Este cadastro ainda não tem Localizar.");
    }
    if (pesquisa->ShowModal() != wxID_OK) {
        return;
    }
    if (pesquisa->Excluido()) {
        Restaurar(pesquisa->Chave());
    }
    else {
        Abrir(pesquisa->Chave());
    }
}

void FrameCadastro::Abrir(const wxString& chave)
{
    AtualizarOpcoes();
    Json registro = cadastro->Ler(chave);
    AoLer(registro);
    SetDados(registro, true);
}

void FrameCadastro::Restaurar(const wxString& chave)
{
    AntesDeRestaurar(cadastro->LerExcluido(chave));
    AtualizarOpcoes();
    Json registro = cadastro->Restaurar(chave);
    AoLer(registro);
    SetDados(registro, true);
}

wxString FrameCadastro::PerguntaExcluir(const Json& registro) const
{
    return wxString::Format(L"Deseja excluir o registro %s?%s", cadastro->Descricao(registro), !cadastro->Herda() ? wxString() :
        wxString::Format(L"\n\nEle sai só de %s, e continua em %s.", cadastro->Titulo(), cadastro->TituloOrigem()));
}

void FrameCadastro::Excluir(void)
{
    if (!cadastro) {
        throw ERPException(L"Este cadastro é só um teste da tela e não usa o banco.");
    }
    AntesDeExcluir(dados);
    if (wxMessageBox(PerguntaExcluir(dados), L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    cadastro->Excluir(dados, [this](const Json& excluido) { AoExcluir(excluido); });
    SetDados(cadastro->Vazio(), false);
}

void FrameCadastro::Gravar(void)
{
    if (!cadastro) {
        throw ERPException(L"Este cadastro é só um teste da tela e não usa o banco.");
    }
    const bool novo = modo == Modo::Novo;
    Json registro = novo ? cadastro->Vazio() : dados;
    for (const auto& campo : m_formulario->LerDados().items()) {
        registro[campo.key()] = campo.value();
    }
    AntesDeGravar(registro);
    const auto ao_gravar = [this](const Json& gravado) { AoGravar(gravado); };
    registro = novo ? cadastro->Incluir(registro, ao_gravar) : cadastro->Alterar(registro, dados, ao_gravar);
    AoLer(registro);
    SetDados(registro, true);
}

void FrameCadastro::OnFecharJanela(wxCloseEvent& event)
{
    if (modo != Modo::Consulta && event.CanVeto() &&
        wxMessageBox(L"Deseja fechar sem gravar?", L"Confirmação",
            wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        event.Veto();
        return;
    }
    if (laco) { // quem abriu com ShowModal() e que destroi
        event.Veto();
        laco->Exit();
        return;
    }
    event.Skip();
}
