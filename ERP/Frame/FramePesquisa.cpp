#include "FramePesquisa.h"
#include "ClassPesquisaRecente.h"
#include "FrameOrdenacao.h"
#include "Util.h"

static const int TAMANHOS[] = { 20, 50, 100, 200, 500 }; // linhas por pagina; o primeiro e o padrao
static const wxString ORIENTACAO = L"Digite o que procura, como parte do nome ou o código, e tecle Enter. Deixe vazio para ver todos.";

FramePesquisa::FramePesquisa(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database)
    : FrameBasico(parent, wxID_ANY, "Pesquisa", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    database(database), cadastro(layout, *database)
{
    SetTitle("Pesquisa - " + cadastro.Titulo());
    m_cboFiltro = new wxComboBox(this, wxID_ANY);
    m_cboFiltro->SetMaxLength(100);
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(540, 280)));
    m_grid->SetNomeArquivo(cadastro.Titulo());
    if (!cadastro.OrdemFixa()) {
        m_grid->AdicionarBotao("Or&denar", wxART_GO_DOWN, [this] { Ordenar(); });
    }

    wxBoxSizer* filtro = new wxBoxSizer(wxHORIZONTAL);
    filtro->Add(new wxStaticText(this, wxID_ANY, "Procurar:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    filtro->Add(m_cboFiltro, 1, wxALIGN_CENTER_VERTICAL);
    m_btnPesquisar = new wxButton(this, wxID_ANY, "&Pesquisar");
    filtro->Add(m_btnPesquisar, 0, wxLEFT, 8);
    m_btnOk = new wxButton(this, wxID_OK, "&Selecionar");
    m_lblAviso = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_btnRestaurar = new wxButton(this, wxID_ANY, "&Restaurar");
    m_btnRestaurar->Hide();
    m_btnAnterior = new wxButton(this, wxID_ANY, "&Anterior");
    m_lblPagina = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_btnProxima = new wxButton(this, wxID_ANY, L"Pró&xima");
    wxBoxSizer* paginas = new wxBoxSizer(wxHORIZONTAL);
    paginas->Add(m_btnAnterior);
    paginas->Add(m_btnProxima, 0, wxLEFT, 8);
    paginas->Add(m_lblPagina, 1, wxALIGN_CENTER_VERTICAL | wxLEFT, 8);
    m_choPorPagina = new wxChoice(this, wxID_ANY);
    for (const int tamanho : TAMANHOS) {
        m_choPorPagina->Append(wxString::Format("%d", tamanho));
    }
    paginas->Add(new wxStaticText(this, wxID_ANY, L"Registros por página:"), 0, wxALIGN_CENTER_VERTICAL);
    paginas->Add(m_choPorPagina, 0, wxALIGN_CENTER_VERTICAL | wxLEFT, 8);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(m_btnRestaurar);
    botoes->AddStretchSpacer();
    botoes->Add(m_btnOk);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(filtro, 0, wxEXPAND | wxALL, 10);
    m_filtros = new wxBoxSizer(wxHORIZONTAL);
    principal->Add(m_filtros, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(paginas, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(m_lblAviso, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);

    // As setas andam no grid, e Page Up e Page Down nas paginas, sem sair do filtro.
    m_cboFiltro->Bind(wxEVT_KEY_DOWN, &FramePesquisa::OnTeclaFiltro, this);
    m_cboFiltro->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { m_btnPesquisar->SetDefault(); });
    m_cboFiltro->Bind(wxEVT_COMBOBOX, [this](wxCommandEvent&) { m_btnPesquisar->SetDefault(); });
    m_cboFiltro->Bind(wxEVT_COMBOBOX_DROPDOWN, [this](wxCommandEvent&) { lista_aberta = true; });
    m_cboFiltro->Bind(wxEVT_COMBOBOX_CLOSEUP, [this](wxCommandEvent&) { lista_aberta = false; });
    m_choPorPagina->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { MudarPorPagina(); });
    m_btnPesquisar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Pesquisar(); });
    m_btnAnterior->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { IrPara(pagina - 1); });
    m_btnProxima->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { IrPara(pagina + 1); });
    m_btnRestaurar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        chave = chave_excluida;
        excluido = true;
        EndModal(wxID_OK);
    });
    m_btnOk->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Escolher(); });
    m_grid->Bind(wxEVT_CHAR_HOOK, &FramePesquisa::OnTeclaGrid, this);
    m_grid->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, [this](wxGridEvent& event) {
        m_grid->Marcar(event.GetRow());
        Escolher();
    });

    m_cboFiltro->SetFocus();
    CentreOnParent();
}

bool FramePesquisa::ProcurarUnico(const wxString& texto)
{
    const DataSet dados = Buscar(texto, 0, 2, {});
    if (dados.linhas.size() != 1) {
        return false;
    }
    chave = dados.linhas[0][0];
    excluido = false;
    return true;
}

int FramePesquisa::ShowModal(void)
{
    return ShowModal(wxEmptyString);
}

int FramePesquisa::ShowModal(const wxString& texto)
{
    Preparar();
    if (!texto.empty()) {
        m_cboFiltro->ChangeValue(texto);
        Pesquisar();
    }
    return FrameBasico::ShowModal();
}

int FramePesquisa::ShowModalTodos(void)
{
    Preparar();
    m_cboFiltro->ChangeValue(wxEmptyString);
    Procurar();
    return FrameBasico::ShowModal();
}

void FramePesquisa::Preparar(void)
{
    if (!TemRegistros()) {
        throw ERPException(wxString::Format(L"Ainda não há registros em \"%s\".", GetTitle().AfterLast('-').Strip(wxString::both)));
    }
    chave.clear();
    excluido = false;
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    LerOrdem();
    procurado.clear();
    pesquisou = false;
    por_pagina = TAMANHOS[0];
    m_choPorPagina->SetSelection(0);
    IrPara(0);
    // A ultima ja vem escolhida, mas so e procurada quando o usuario pedir.
    MostrarRecentes(ClassPesquisaRecente(*database, NomeClasse()).Ler());
    m_btnPesquisar->SetDefault();
}

DataSet FramePesquisa::Buscar(const wxString& texto, int pular, int quantidade,
    const std::vector<OrdemCampo>& ordem)
{
    return cadastro.Pesquisar(texto, pular, quantidade, ordem);
}

wxString FramePesquisa::CaminhoRegistro(void) const
{
    return ClassRegistro::CaminhoUsuario(*database) + "\\Pesquisa\\" + NomeClasse();
}

// Cada item e a coluna e o sentido, como em "nome desc".
void FramePesquisa::LerOrdem(void)
{
    ordem.clear();
    for (const wxString& item : ClassRegistro(CaminhoRegistro()).LerLista("Ordem")) {
        ordem.push_back({ item.BeforeLast(' '), item.AfterLast(' ') == "desc" });
    }
}

void FramePesquisa::Ordenar(void)
{
    std::vector<FrameOrdenacao::Campo> campos;
    for (const auto& coluna : Colunas()) {
        campos.push_back({ coluna.nome, m_grid->Titulo(coluna.nome) });
    }
    FrameOrdenacao frame(this, campos, ordem);
    if (frame.ShowModal() != wxID_OK) {
        return;
    }
    ordem = frame.Ordem(); // o resultado da tela fica como esta, tambem nas outras paginas
    ClassRegistro registro(CaminhoRegistro());
    if (ordem.empty()) {
        registro.Apagar("Ordem");
        return;
    }
    std::vector<wxString> lista;
    for (const OrdemCampo& campo : ordem) {
        lista.push_back(campo.coluna + (campo.decrescente ? " desc" : " asc"));
    }
    registro.GravarLista("Ordem", lista);
}

void FramePesquisa::MostrarRecentes(const std::vector<wxString>& recentes)
{
    // Se a ultima foi vazia, o campo fica vazio, sem uma linha em branco na lista.
    const bool vazia = !recentes.empty() && recentes[0].empty();
    m_cboFiltro->Set(std::vector<wxString>(recentes.begin() + (vazia ? 1 : 0), recentes.end()));
    if (vazia) {
        m_cboFiltro->ChangeValue(wxEmptyString);
    }
    else if (!recentes.empty()) {
        m_cboFiltro->SetSelection(0);
        m_cboFiltro->SelectAll();
    }
}

void FramePesquisa::Pesquisar(void)
{
    try {
        MostrarRecentes(ClassPesquisaRecente(*database, NomeClasse()).Guardar(m_cboFiltro->GetValue().Strip(wxString::both)));
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
    Procurar();
}

void FramePesquisa::Procurar(void)
{
    procurado = m_cboFiltro->GetValue().Strip(wxString::both);
    pesquisou = true;
    ordem_atual = ordem;
    IrPara(0);
}

void FramePesquisa::MudarPorPagina(void)
{
    const int primeira = pagina * por_pagina;
    por_pagina = TAMANHOS[m_choPorPagina->GetSelection()];
    if (pesquisou) {
        IrPara(primeira / por_pagina); // a que tem a primeira linha de antes
        m_choPorPagina->SetFocus();
    }
}

void FramePesquisa::IrPara(int nova)
{
    DataSet dados;
    wxString aviso;
    chave_excluida.clear();
    try {
        wxBusyCursor ampulheta;
        if (!pesquisou) {
            aviso = ORIENTACAO;
        }
        else {
            dados = Buscar(procurado, nova * por_pagina, por_pagina + 1, ordem_atual); // uma a mais, para saber se ha outra pagina
            if (dados.linhas.empty()) {
                aviso = nova == 0 && !procurado.empty() ? ProcurarExcluido(procurado) : wxString(nova == 0 ? L"Nenhum registro encontrado." : L"Não há mais registros.");
            }
        }
    }
    catch (const ERPException& e) {
        dados = DataSet();
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
    const bool ha_mais = dados.linhas.size() > static_cast<size_t>(por_pagina);
    if (ha_mais) {
        dados.linhas.resize(por_pagina);
    }
    pagina = nova;
    Mostrar(dados);
    m_btnAnterior->Enable(pagina > 0);
    m_btnProxima->Enable(ha_mais);
    m_lblPagina->SetLabelText(pagina > 0 || ha_mais ? wxString::Format(L"Página %d", pagina + 1) : wxString());
    Avisar(aviso);

    m_cboFiltro->ChangeValue(procurado); // o do grid, se ja tinha digitado outro
    m_cboFiltro->SetFocus();
    m_cboFiltro->SelectAll(); // para digitar outro por cima
}

void FramePesquisa::Mostrar(DataSet dados)
{
    const std::vector<DataSet::Coluna> colunas = Colunas();
    dados.colunas.resize(colunas.size()); // sem resultado, o grid mostra so os titulos
    for (size_t i = 0; i < colunas.size(); i++) {
        dados.colunas[i].nome = colunas[i].nome;
        dados.colunas[i].titulo = colunas[i].titulo;
    }
    m_grid->SetDados(dados);
    for (int i = 0; i < m_grid->GetNumberRows(); i++) { // a numeracao segue entre as paginas
        m_grid->SetRowLabelValue(i, wxString::Format("%d", pagina * por_pagina + i + 1));
    }
    AoMostrar();

    const bool achou = !dados.linhas.empty();
    m_btnOk->Enable(achou);
    if (achou) {
        m_grid->Marcar(0);
        m_btnOk->SetDefault(); // o proximo Enter escolhe
    }
}

wxString FramePesquisa::ProcurarExcluido(const wxString& texto)
{
    if (const auto achado = cadastro.ProcurarExcluido(texto)) {
        chave_excluida = achado->chave;
        return achado->aviso;
    }
    return L"Nenhum registro encontrado.";
}

void FramePesquisa::Avisar(const wxString& aviso)
{
    m_lblAviso->SetLabelText(aviso);
    m_lblAviso->Wrap(m_grid->GetSize().x);
    m_btnRestaurar->Show(!chave_excluida.empty());
    Layout();
}

int FramePesquisa::LinhaAtual(void) const
{
    const int linha = m_grid->GetGridCursorRow();
    return linha < m_grid->GetNumberRows() ? linha : -1;
}

wxString FramePesquisa::Celula(int linha, const wxString& coluna) const
{
    const std::vector<DataSet::Coluna> colunas = Colunas();
    for (size_t i = 0; i < colunas.size(); i++) {
        if (colunas[i].nome == coluna) {
            return m_grid->GetCellValue(linha, static_cast<int>(i));
        }
    }
    return wxString();
}

void FramePesquisa::AdicionarFiltro(wxWindow* controle)
{
    m_filtros->Add(controle, 0, wxALIGN_CENTER_VERTICAL | wxBOTTOM | wxRIGHT, 8);
    controle->MoveBeforeInTabOrder(m_grid->Janela());
}

void FramePesquisa::AdicionarPeriodo(void)
{
    const auto data = [this](const wxString& rotulo) {
        AdicionarFiltro(new wxStaticText(this, wxID_ANY, rotulo));
        DateTextCtrl* controle = new DateTextCtrl(this);
        AdicionarFiltro(controle);
        // Depois da primeira pesquisa, o Enter escolheria o registro do cursor.
        controle->Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
            if (pesquisou && (event.GetKeyCode() == WXK_RETURN || event.GetKeyCode() == WXK_NUMPAD_ENTER)) {
                Repetir();
                return;
            }
            event.Skip();
        });
        return controle;
    };
    m_txtDe = data("De:");
    m_txtAte = data(L"Até:");
}

FramePesquisa::Periodo FramePesquisa::LerPeriodo(void) const
{
    const wxDateTime de = m_txtDe->Data(), ate = m_txtAte->Data();
    if (de.IsValid() && ate.IsValid() && de > ate) {
        throw ERPException(L"O começo do período é depois do fim.");
    }
    return { de.IsValid() ? de.FormatISODate() : wxString(), ate.IsValid() ? ate.FormatISODate() : wxString() };
}

void FramePesquisa::SetPeriodo(const wxDateTime& de, const wxDateTime& ate)
{
    m_txtDe->SetData(de);
    m_txtAte->SetData(ate);
}

void FramePesquisa::Repetir(void)
{
    if (pesquisou) {
        IrPara(0);
    }
}

void FramePesquisa::Atualizar(void)
{
    if (!pesquisou) {
        m_cboFiltro->ChangeValue(wxEmptyString);
        Procurar();
    }
    else {
        const int linha = LinhaAtual();
        const wxString atual = linha < 0 ? wxString() : m_grid->GetCellValue(linha, 0);
        IrPara(pagina);
        if (m_grid->GetNumberRows() == 0 && pagina > 0) { // os desta pagina nao atendem mais ao filtro
            IrPara(pagina - 1);
        }
        for (int i = 0; i < m_grid->GetNumberRows(); i++) {
            if (m_grid->GetCellValue(i, 0) == atual) {
                m_grid->Marcar(i);
            }
        }
    }
    m_grid->SetFocus();
}

void FramePesquisa::Escolher(void)
{
    const int linha = LinhaAtual();
    if (linha < 0) {
        return;
    }
    chave = m_grid->GetCellValue(linha, 0);
    EndModal(wxID_OK);
}

bool FramePesquisa::TeclaDePagina(int tecla)
{
    if (tecla != WXK_PAGEUP && tecla != WXK_PAGEDOWN) {
        return false;
    }
    if ((tecla == WXK_PAGEUP ? m_btnAnterior : m_btnProxima)->IsEnabled()) {
        IrPara(tecla == WXK_PAGEUP ? pagina - 1 : pagina + 1);
    }
    return true;
}

void FramePesquisa::OnTeclaFiltro(wxKeyEvent& event)
{
    // Sem resultado, ou com outro texto digitado, as setas andam nas ultimas pesquisas.
    const int tecla = event.GetKeyCode();
    if (lista_aberta || event.HasAnyModifiers() || m_grid->GetNumberRows() == 0
        || m_cboFiltro->GetValue().Strip(wxString::both) != procurado) {
        event.Skip();
        return;
    }
    if (TeclaDePagina(tecla)) {
        return;
    }
    if (tecla == WXK_DOWN || tecla == WXK_UP) {
        m_grid->Marcar(m_grid->GetGridCursorRow() + (tecla == WXK_DOWN ? 1 : -1));
        return;
    }
    event.Skip();
}

void FramePesquisa::OnTeclaGrid(wxKeyEvent& event)
{
    const int tecla = event.GetKeyCode();
    if (event.GetModifiers() == wxMOD_NONE && (tecla == WXK_RETURN || tecla == WXK_NUMPAD_ENTER)) {
        Escolher(); // o wxGrid desceria uma linha
    }
    else if (!TeclaDePagina(tecla)) {
        event.Skip();
    }
}
