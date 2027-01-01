#include "Grid.h"
#include "ClassRegistro.h"
#include "FrameColunasGrid.h"
#include "Util.h"
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <set>

using Json = nlohmann::ordered_json;

static const wxString NOME_REGISTRO = "Colunas";

Grid::Grid(wxWindow* parent)
    : wxGrid(new wxPanel(parent), wxID_ANY)
{
    CreateGrid(0, 0);
    EnableEditing(false);
    // As celulas nao sao digitadas: Tab passa direto para o proximo controle, e as setas
    // andam na tabela.
    Bind(wxEVT_GRID_TABBING, [this](wxGridEvent& event) {
        Navigate(event.ShiftDown() ? wxNavigationKeyEvent::IsBackward : wxNavigationKeyEvent::IsForward);
    });
    SetRowLabelSize(40);
    SetColLabelSize(24);
    SetLabelFont(Janela()->GetFont()); // a dos rotulos das telas, sem negrito

    m_painelCima = new wxPanel(Janela());
    m_painelCima->SetSizer(new wxBoxSizer(wxHORIZONTAL));
    m_painelCima->MoveBeforeInTabOrder(this);
    m_painelCima->Hide(); // ate ter algum botao
    m_painel = new wxPanel(Janela());
    m_painel->SetSizer(new wxBoxSizer(wxHORIZONTAL));
    m_lblSomas = new wxStaticText(m_painel, wxID_ANY, wxEmptyString);
    m_lblSomas->Hide();
    m_painel->GetSizer()->AddStretchSpacer(); // os botoes entram antes dele
    m_painel->GetSizer()->Add(m_lblSomas, 0, wxALIGN_CENTER_VERTICAL | wxLEFT | wxRIGHT, 4);
    m_btnSalvar = AdicionarBotao("Salvar Tabela &TXT", wxEmptyString, [this] { SalvarTXT(); });
    m_btnCopiar = AdicionarBotao("C&opiar Clipboard", wxEmptyString, [this] { Copiar(); });
    m_btnColunas = AdicionarBotao("Config&urar Colunas", wxEmptyString, [this] { AjustarColunas(); });

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_painelCima, 0, wxEXPAND);
    principal->Add(this, 1, wxEXPAND);
    principal->Add(m_painel, 0, wxEXPAND);
    Janela()->SetSizer(principal);
    AtualizarBotoes();

    // O destaque novo do wxGrid 3.3 e os redesenhos parciais contam com as colunas na
    // ordem original: com uma oculta ou movida, a linha marcada nao apareceria.
#if wxCHECK_VERSION(3, 3, 0)
    DisableOverlaySelection();
#endif
    Bind(wxEVT_GRID_RANGE_SELECTED, [this](wxGridRangeSelectEvent& event) {
        GetGridWindow()->Refresh();
        event.Skip();
    });
    Bind(wxEVT_GRID_COL_SIZE, [this](wxGridSizeEvent& event) {
        event.Skip();
        const int indice = event.GetRowOrCol();
        CallAfter([this, indice] { Executar([this, indice] { GuardarLargura(indice); }); });
    });
}

wxButton* Grid::AdicionarBotao(const wxString& rotulo, const wxArtID& icone, std::function<void(void)> funcao,
    Painel painel)
{
    const bool em_cima = painel == Painel::EmCima;
    wxButton* botao = new wxButton(em_cima ? m_painelCima : m_painel, wxID_ANY, rotulo, wxDefaultPosition, wxDefaultSize,
        icone.empty() ? wxBU_EXACTFIT : 0);
    if (!icone.empty()) {
        botao->SetBitmap(wxArtProvider::GetBitmap(icone, wxART_BUTTON, wxSize(16, 16)));
        botao->SetBitmapPosition(wxLEFT);
    }
    else {
        botao->SetMinSize(botao->GetBestSize() + FromDIP(wxSize(8, 0))); // o texto nao encosta na borda
    }
    botao->Bind(wxEVT_BUTTON, [this, funcao](wxCommandEvent&) {
        Executar(funcao);
        SetFocus(); // senao o proximo Enter repetiria o botao
    });
    wxSizer* sizer = botao->GetParent()->GetSizer();
    sizer->Insert(sizer->GetItemCount() - (em_cima ? 0 : 2), botao, 0, (em_cima ? wxBOTTOM : wxTOP) | wxRIGHT | wxEXPAND, 4);
    if (em_cima) {
        m_painelCima->Show();
        m_painelCima->Layout(); // com a tela ja montada, o botao novo ficaria no canto, atras dos outros
        Janela()->Layout();
    }
    return botao;
}

void Grid::MostrarBotao(Botao botao, bool mostrar)
{
    MostrarBotao(botao == Botao::SalvarTXT ? m_btnSalvar : botao == Botao::Copiar ? m_btnCopiar : m_btnColunas, mostrar);
}

void Grid::MostrarBotao(wxButton* botao, bool mostrar)
{
    if (!botao->Show(mostrar)) {
        return; // ja estava assim
    }
    wxWindow* painel = botao->GetParent();
    const wxWindowList& botoes = painel->GetChildren();
    painel->Show(std::any_of(botoes.begin(), botoes.end(), [](const wxWindow* janela) { return janela->IsShown(); }));
    painel->Layout();
    Janela()->Layout();
}

void Grid::SetSomas(const std::vector<Soma>& somas)
{
    this->somas = somas;
    MostrarSomas();
}

void Grid::MostrarSomas(void)
{
    wxString texto;
    for (const Soma& soma : somas) {
        texto += (texto.empty() ? "" : "      ") + wxString::Format("Soma de %s: %s", Titulo(soma.coluna), soma.texto);
    }
    m_lblSomas->SetLabelText(texto);
    m_lblSomas->Show(!texto.empty());
    m_painel->Layout();
}

wxString Grid::Titulo(const wxString& nome) const
{
    const auto coluna = std::find_if(colunas.begin(), colunas.end(), [&](const ColunaGrid& outra) { return outra.nome == nome; });
    return coluna == colunas.end() ? nome : GetColLabelValue(coluna->indice);
}

void Grid::SetDados(const DataSet& dataset)
{
    wxGridUpdateLocker bloqueio(this);
    const std::vector<ColunaGrid> antes = std::move(colunas);
    colunas.clear();
    for (const auto& coluna : dataset.colunas) {
        ColunaGrid nova;
        nova.original = coluna.titulo.empty() ? coluna.nome : coluna.titulo;
        nova.indice = static_cast<int>(colunas.size());
        // Uma consulta pode repetir o nome, como em "select a.id, b.id".
        nova.nome = coluna.nome;
        const auto repetido = [&](const ColunaGrid& outra) { return outra.nome == nova.nome; };
        for (int i = 2; std::any_of(colunas.begin(), colunas.end(), repetido); i++) {
            nova.nome = wxString::Format("%s#%d", coluna.nome, i);
        }
        colunas.push_back(nova);
    }
    if (registro.empty() && !std::equal(antes.begin(), antes.end(), colunas.begin(), colunas.end(),
        [](const ColunaGrid& a, const ColunaGrid& b) { return a.nome == b.nome; })) {
        ajustes.clear(); // outra consulta
    }

    MostrarTodas();
    DataSetToGrid(dataset, this);
    for (int col = 0; col < GetNumberCols(); col++) { // um texto longo nao empurra as outras colunas
        SetColSize(col, std::min(GetColSize(col), FromDIP(500)));
    }
    AplicarAjustes();
    AtualizarBotoes();
}

void Grid::AlterarLinha(int linha, const std::vector<wxString>& valores)
{
    for (int i = 0; i < static_cast<int>(valores.size()); i++) {
        if (GetCellValue(linha, i) != valores[i]) {
            SetCellValue(linha, i, valores[i]);
            if (IsColShown(i) && colunas[i].largura == 0) {
                AutoSizeColumn(i, false);
            }
        }
    }
}

void Grid::Limpar(void)
{
    if (GetNumberRows() > 0) {
        DeleteRows(0, GetNumberRows());
    }
    AtualizarBotoes();
}

void Grid::SetRegistro(const wxString& caminho)
{
    registro = caminho;
    LerAjustes();
    AplicarAjustes();
}

void Grid::AtualizarBotoes(void)
{
    m_btnSalvar->Enable(GetNumberRows() > 0);
    m_btnCopiar->Enable(GetNumberRows() > 0);
    m_btnColunas->Enable(!colunas.empty());
}

// ---------------------------------------------------------------- colunas

std::vector<ColunaGrid> Grid::ColunasNaOrdem(void) const
{
    std::vector<ColunaGrid> ordem;
    for (const ColunaGrid& ajuste : ajustes) {
        const auto igual = [&](const ColunaGrid& outra) { return outra.nome == ajuste.nome; };
        const auto coluna = std::find_if(colunas.begin(), colunas.end(), igual);
        if (coluna != colunas.end() && std::none_of(ordem.begin(), ordem.end(), igual)) {
            ordem.push_back(*coluna);
            ordem.back().titulo = ajuste.titulo;
            ordem.back().visivel = ajuste.visivel;
            ordem.back().largura = ajuste.largura;
        }
    }
    // Coluna nova entra depois da que vem antes dela nos dados.
    for (size_t i = 0; i < colunas.size(); i++) {
        const auto na_ordem = [&](size_t qual) {
            return std::find_if(ordem.begin(), ordem.end(),
                [&](const ColunaGrid& outra) { return outra.indice == colunas[qual].indice; });
        };
        if (na_ordem(i) == ordem.end()) {
            ColunaGrid nova = colunas[i];
            nova.largura = 0;
            ordem.insert(i == 0 ? ordem.begin() : na_ordem(i - 1) + 1, nova);
        }
    }
    if (std::none_of(ordem.begin(), ordem.end(), [](const ColunaGrid& coluna) { return coluna.visivel; })) {
        for (ColunaGrid& coluna : ordem) {
            coluna.visivel = true;
        }
    }
    return ordem;
}

void Grid::MostrarTodas(void)
{
    ResetColPos();
    for (int i = 0; i < GetNumberCols(); i++) {
        if (!IsColShown(i)) {
            ShowCol(i);
        }
    }
}

void Grid::AplicarAjustes(void)
{
    if (colunas.empty()) {
        return;
    }
    wxGridUpdateLocker bloqueio(this);
    MostrarTodas();
    wxArrayInt posicoes;
    for (const ColunaGrid& coluna : ColunasNaOrdem()) {
        posicoes.push_back(coluna.indice);
        const wxString titulo = coluna.titulo.empty() ? coluna.original : coluna.titulo;
        int& aplicada = colunas[coluna.indice].largura;
        const bool medir = GetColLabelValue(coluna.indice) != titulo || aplicada != 0;
        SetColLabelValue(coluna.indice, titulo);
        if (coluna.largura != 0) {
            SetColSize(coluna.indice, FromDIP(coluna.largura));
        }
        else {
            if (medir) {
                AutoSizeColumn(coluna.indice, false);
            }
            SetColSize(coluna.indice, std::max(GetColSize(coluna.indice), FromDIP(40)));
        }
        aplicada = coluna.largura;
        if (!coluna.visivel) {
            HideCol(coluna.indice);
        }
    }
    SetColumnsOrder(posicoes);
    MostrarSomas(); // usam o titulo da coluna

    // O cursor nao pode ficar em uma coluna oculta.
    if (GetGridCursorRow() >= 0 && !IsColShown(GetGridCursorCol())) {
        if (DesfazerMarca()) {
            Marcar(GetGridCursorRow());
        }
        else {
            SetGridCursor(GetGridCursorRow(), GridColunasVisiveis(this).front());
        }
    }
}

void Grid::LerAjustes(void)
{
    ajustes.clear();
    const Json lista = Json::parse(ClassRegistro(registro).LerTexto(NOME_REGISTRO).utf8_string(), nullptr, false);
    for (const auto& item : lista.is_array() ? lista : Json::array()) { // invalido: de fabrica
        if (item.is_object() && item.contains("coluna") && item["coluna"].is_string()) {
            ColunaGrid ajuste;
            ajuste.nome = wxString::FromUTF8(item["coluna"].get<std::string>());
            if (item.contains("titulo") && item["titulo"].is_string()) {
                ajuste.titulo = wxString::FromUTF8(item["titulo"].get<std::string>());
            }
            ajuste.visivel = !item.contains("visivel") || item["visivel"] != false;
            if (item.contains("largura") && item["largura"].is_number_integer()) {
                ajuste.largura = std::clamp(item["largura"].get<int>(), 0, 5000);
            }
            ajustes.push_back(ajuste);
        }
    }
}

void Grid::GravarAjustes(void)
{
    if (registro.empty()) {
        return;
    }
    if (ajustes.empty()) {
        ClassRegistro(registro).Apagar(NOME_REGISTRO);
        return;
    }
    Json lista = Json::array();
    for (const ColunaGrid& ajuste : ajustes) {
        lista.push_back({ { "coluna", ajuste.nome.utf8_string() }, { "titulo", ajuste.titulo.utf8_string() },
            { "visivel", ajuste.visivel }, { "largura", ajuste.largura } });
    }
    ClassRegistro(registro).GravarTexto(NOME_REGISTRO, wxString::FromUTF8(lista.dump()));
}

void Grid::AjustarColunas(void)
{
    FrameColunasGrid frame(wxGetTopLevelParent(this), ColunasNaOrdem(), !registro.empty());
    if (frame.ShowModal() != wxID_OK) {
        return;
    }
    ajustes = frame.Colunas();
    bool de_fabrica = true;
    for (size_t i = 0; i < ajustes.size(); i++) {
        de_fabrica = de_fabrica && ajustes[i].visivel && ajustes[i].titulo.empty() && ajustes[i].largura == 0
            && ajustes[i].indice == static_cast<int>(i);
    }
    if (de_fabrica) {
        ajustes.clear();
    }
    AplicarAjustes();
    GravarAjustes();
}

// O usuario arrastou a borda da coluna.
void Grid::GuardarLargura(int indice)
{
    if (indice >= static_cast<int>(colunas.size()) || !IsColShown(indice)) {
        return;
    }
    ajustes = ColunasNaOrdem();
    for (ColunaGrid& ajuste : ajustes) {
        if (ajuste.indice == indice) {
            ajuste.largura = ToDIP(GetColSize(indice));
            colunas[indice].largura = ajuste.largura;
        }
    }
    GravarAjustes();
}

// ---------------------------------------------------------------- linhas

void Grid::Marcar(int linha)
{
    if (linha >= 0 && linha < GetNumberRows()) {
        const int atual = GetGridCursorCol();
        const int coluna = atual >= 0 && IsColShown(atual) ? atual : GridColunasVisiveis(this).front();
        SetGridCursor(linha, coluna);
        SelectBlock(linha, coluna, linha, coluna); // o cursor so aparece com o foco na tabela
        MakeCellVisible(linha, coluna);
    }
}

std::vector<int> Grid::LinhasEscolhidas(void) const
{
    std::set<int> linhas;
    for (const wxGridBlockCoords& bloco : GetSelectedBlocks()) {
        for (int linha = bloco.GetTopRow(); linha <= bloco.GetBottomRow(); linha++) {
            linhas.insert(linha);
        }
    }
    const int atual = GetGridCursorRow();
    if (linhas.empty() && atual >= 0 && atual < GetNumberRows()) {
        linhas.insert(atual);
    }
    return { linhas.begin(), linhas.end() };
}

// ---------------------------------------------------------------- botoes

void Grid::Executar(const std::function<void(void)>& acao)
{
    try {
        acao();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, wxGetTopLevelParent(this));
    }
}

// A celula de Marcar() so mostra onde esta o cursor: nao foi o usuario que selecionou.
bool Grid::DesfazerMarca(void)
{
    const wxGridBlocks blocos = GetSelectedBlocks();
    auto bloco = blocos.begin();
    if (bloco != blocos.end() && *bloco == wxGridBlockCoords(GetGridCursorRow(), GetGridCursorCol(),
            GetGridCursorRow(), GetGridCursorCol()) && ++bloco == blocos.end() && GetSelectedRows().empty()) {
        ClearSelection();
        return true;
    }
    return false;
}

void Grid::SalvarTXT(void)
{
    DesfazerMarca();
    wxString nome = nome_arquivo;
    for (const wxUniChar proibido : wxFileName::GetForbiddenChars()) {
        nome.Replace(proibido, "_");
    }
    wxFileDialog dialogo(wxGetTopLevelParent(this), "Salvar Tabela TXT", wxEmptyString, nome + ".txt",
        "Arquivo de texto (*.txt)|*.txt", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialogo.ShowModal() == wxID_OK) {
        SalvarTexto(dialogo.GetPath(), GridToPrettyTable(this, true, GridRightCols(this)));
    }
}

void Grid::Copiar(void)
{
    DesfazerMarca();
    CopiarTexto(GridToTabulado(this));
}
