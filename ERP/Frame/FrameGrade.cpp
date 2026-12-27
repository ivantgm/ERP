#include "FrameGrade.h"
#include "Grid.h"
#include "Util.h"
#include <wx/tokenzr.h>
#include <algorithm>
#include <set>

static const wxChar* const CONTROLES = L"VLN"; // na ordem da lista

FrameGrade::FrameGrade(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& familia)
    : FrameBasico(parent, wxID_ANY, "Gerar grade", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    database(database), grade(*database, familia)
{
    SetTitle("Gerar grade - " + grade.NomeFamilia());
    m_choModelo = new wxChoice(this, wxID_ANY);
    for (const ClassGrade::Modelo& modelo : grade.Modelos()) {
        m_choModelo->Append(wxControl::EscapeMnemonics(modelo.titulo));
    }
    m_txtSKU = new wxTextCtrl(this, wxID_ANY);
    m_txtSKU->SetMaxLength(40);
    m_choUnidade = new wxChoice(this, wxID_ANY);
    for (const auto& linha : database->Execute("SELECT id, sigla, descricao FROM unidade WHERE u_delete IS NULL ORDER BY sigla").linhas) {
        unidades.push_back(linha[0]);
        m_choUnidade->Append(linha[1] + " - " + linha[2]);
    }
    m_choLote = new wxChoice(this, wxID_ANY);
    for (const wxString& opcao : { wxString("Lote e validade"), wxString(L"Só lote"), wxString("Sem lote") }) {
        m_choLote->Append(opcao);
    }
    m_txtPreco = new wxTextCtrl(this, wxID_ANY);

    const auto rotulo = [this](const wxString& texto) { return new wxStaticText(this, wxID_ANY, texto); };
    const auto coluna = [&](wxSizer* linha, const wxString& texto, wxWindow* controle, int proporcao) {
        wxStaticText* titulo = rotulo(wxControl::EscapeMnemonics(texto));
        titulo->MoveBeforeInTabOrder(controle);
        wxBoxSizer* caixa = new wxBoxSizer(wxVERTICAL);
        caixa->Add(titulo, 0, wxBOTTOM, 2);
        caixa->Add(controle, 0, wxEXPAND);
        linha->Add(caixa, proporcao, wxRIGHT, 8);
    };
    wxBoxSizer* modelo = new wxBoxSizer(wxHORIZONTAL);
    coluna(modelo, "Copiar os outros dados deste produto", m_choModelo, 3);
    coluna(modelo, L"Começo do SKU", m_txtSKU, 2);
    wxBoxSizer* comum = new wxBoxSizer(wxHORIZONTAL);
    coluna(comum, "Unidade", m_choUnidade, 2);
    coluna(comum, "Controle de lote", m_choLote, 2);
    coluna(comum, L"Preço de venda", m_txtPreco, 1);
    wxBoxSizer* opcoes = new wxBoxSizer(wxHORIZONTAL);
    for (const ClassGrade::Opcao& opcao : grade.Opcoes()) {
        wxString valores;
        for (const wxString& valor : opcao.valores) {
            valores += valor + "\n";
        }
        wxTextCtrl* campo = new wxTextCtrl(this, wxID_ANY, valores, wxDefaultPosition, FromDIP(wxSize(180, 96)), wxTE_MULTILINE);
        coluna(opcoes, opcao.nome + ", um valor em cada linha", campo, 1);
        campo->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Mostrar(); });
        m_valores.push_back(campo);
    }

    m_grid = new Grid(this);
    m_grid->SetNomeArquivo("grade");
    m_grid->SetMinSize(FromDIP(wxSize(780, 220)));
    m_grid->AdicionarBotao("Alterar S&KU", wxART_EDIT, [this] { MudarSKU(); }, Grid::Painel::EmCima);
    m_grid->AdicionarBotao("Tirar ou de&volver", wxART_DELETE, [this] { Tirar(); }, Grid::Painel::EmCima);
    m_lblTotal = rotulo(wxEmptyString);
    m_btnCriar = new wxButton(this, wxID_ANY, "Criar &produtos");
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(m_lblTotal, 1, wxALIGN_CENTER_VERTICAL);
    botoes->Add(m_btnCriar);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(modelo, 0, wxEXPAND | wxALL, 10);
    principal->Add(comum, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    principal->Add(opcoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);

    m_choModelo->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { EscolherModelo(); });
    m_txtSKU->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Mostrar(); });
    m_grid->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, [this](wxGridEvent&) {
        try {
            MudarSKU();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    m_btnCriar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        try {
            Criar();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    m_choModelo->SetSelection(0);
    EscolherModelo();
    m_valores[0]->SetFocus();
    CentreOnParent();
}

void FrameGrade::EscolherModelo(void)
{
    const ClassGrade::Modelo& modelo = grade.Modelos().at(m_choModelo->GetSelection());
    const auto unidade = std::find(unidades.begin(), unidades.end(), modelo.comum.unidade);
    m_choUnidade->SetSelection(unidade == unidades.end() ? wxNOT_FOUND : static_cast<int>(unidade - unidades.begin()));
    m_choLote->SetSelection(wxString(CONTROLES).Find(modelo.comum.controle_lote));
    m_txtPreco->ChangeValue(FormatarNumero(modelo.comum.preco_venda, 2));
    m_txtSKU->ChangeValue(modelo.inicio_sku);
    Mostrar();
}

void FrameGrade::Mostrar(void)
{
    std::vector<ClassGrade::Textos> valores;
    for (const wxTextCtrl* campo : m_valores) {
        ClassGrade::Textos lista;
        for (const wxString& linha : wxStringTokenize(campo->GetValue(), "\r\n", wxTOKEN_STRTOK)) {
            lista.push_back(linha);
        }
        valores.push_back(lista);
    }
    wxString aviso;
    itens.clear();
    try {
        itens = grade.Combinar(valores, m_txtSKU->GetValue());
    }
    catch (const ERPException& e) {
        aviso = e.Mensagem();
    }

    DataSet dados;
    dados.colunas = { { "sku", false, "SKU" }, { "nome", false, "Nome" } };
    for (const ClassGrade::Opcao& opcao : grade.Opcoes()) {
        dados.colunas.push_back({ opcao.nome });
    }
    dados.colunas.push_back({ "situacao", false, L"Situação" });
    size_t criar = 0;
    for (ClassGrade::Item& item : itens) {
        const auto ajuste = ajustes.find(item.valores);
        if (ajuste != ajustes.end() && item.existente.empty()) {
            item.sku = ajuste->second.sku.empty() || !item.excluido.empty() ? item.sku : ajuste->second.sku;
            item.criar = !ajuste->second.tirado;
            item.situacao = item.criar ? item.situacao : wxString(L"Não será criado");
        }
        criar += item.criar ? 1 : 0;
        std::vector<wxString> linha = { item.sku, item.nome };
        linha.insert(linha.end(), item.valores.begin(), item.valores.end());
        linha.push_back(item.situacao);
        dados.linhas.push_back(linha);
    }
    m_grid->SetDados(dados);
    m_btnCriar->Enable(criar > 0);
    m_lblTotal->SetLabelText(!aviso.empty() ? aviso : itens.empty() ? wxString(L"Informe ao menos um valor em cada opção.") :
        wxString::Format(L"%zu combinações, %zu para criar.", itens.size(), criar));
}

void FrameGrade::MudarSKU(void)
{
    const int linha = m_grid->GetGridCursorRow();
    if (linha < 0 || linha >= static_cast<int>(itens.size())) {
        return;
    }
    const ClassGrade::Item& item = itens[linha];
    if (!item.existente.empty() || !item.excluido.empty()) {
        throw ERPException(L"Este produto já tem um SKU. Para mudar, use o cadastro de produtos.");
    }
    const wxString sku = wxGetTextFromUser(wxString::Format("SKU de \"%s\":", item.nome), "Alterar SKU", item.sku, this).Strip(wxString::both).Upper();
    if (sku.empty() || sku == item.sku) {
        return;
    }
    grade.ConferirSKU(sku);
    if (std::any_of(itens.begin(), itens.end(), [&](const ClassGrade::Item& outro) { return &outro != &item && outro.sku.IsSameAs(sku, false); })) {
        throw ERPException(wxString::Format(L"O SKU \"%s\" já está em outra linha da tabela.", sku));
    }
    ajustes[item.valores].sku = sku;
    Mostrar();
    m_grid->Marcar(linha);
}

void FrameGrade::Tirar(void)
{
    const int linha = m_grid->GetGridCursorRow();
    if (linha < 0 || linha >= static_cast<int>(itens.size())) {
        return;
    }
    if (!itens[linha].existente.empty()) {
        throw ERPException(L"Este produto já existe e não será criado de novo.");
    }
    ajustes[itens[linha].valores].tirado = itens[linha].criar;
    Mostrar();
    m_grid->Marcar(linha);
}

void FrameGrade::Criar(void)
{
    ClassGrade::Comum comum = grade.Modelos().at(m_choModelo->GetSelection()).comum;
    if (m_choUnidade->GetSelection() == wxNOT_FOUND || m_choLote->GetSelection() == wxNOT_FOUND) {
        throw ERPException(L"Escolha a unidade e o controle de lote.");
    }
    comum.unidade = unidades[m_choUnidade->GetSelection()];
    comum.controle_lote = wxString(CONTROLES[m_choLote->GetSelection()]);
    TextoNumero preco;
    const wxString texto = m_txtPreco->GetValue().Strip(wxString::both);
    if (!texto.empty() && (!LerTextoNumero(texto, preco) || preco.negativo)) {
        m_txtPreco->SetFocus();
        throw ERPException(L"O preço de venda precisa ser um número, como 49,90, ou ficar vazio.");
    }
    comum.preco_venda = texto.empty() ? wxString() : preco.Texto(".");

    std::set<wxString> skus;
    size_t criar = 0, restaurar = 0;
    for (const ClassGrade::Item& item : itens) {
        if (!item.criar) {
            continue;
        }
        (item.excluido.empty() ? criar : restaurar)++;
        if (item.excluido.empty()) {
            grade.ConferirSKU(item.sku);
        }
        if (!skus.insert(item.sku.Lower()).second) { // um mudado a mao e outro montado depois
            throw ERPException(wxString::Format(L"O SKU \"%s\" está em mais de uma linha da tabela.", item.sku));
        }
    }
    const wxString restaurados = restaurar == 0 ? wxString() : wxString::Format(L"\n\nE restaurar os que foram excluídos (%zu)?", restaurar);
    if (wxMessageBox((criar == 0 ? wxString::Format(L"Deseja restaurar os produtos excluídos (%zu)?", restaurar) :
                wxString::Format(L"Deseja criar os produtos novos (%zu)?", criar) + restaurados),
            L"Confirmação", wxYES_NO | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    ClassGrade::Resultado resultado;
    {
        wxBusyCursor ampulheta;
        resultado = grade.Criar(itens, comum);
    }
    wxMessageBox((resultado.criados > 0 ? wxString::Format(L"Produtos criados: %zu.\n", resultado.criados) : wxString()) +
        (resultado.restaurados > 0 ? wxString::Format(L"Produtos restaurados: %zu.\n", resultado.restaurados) : wxString()) +
        L"\nO GTIN, as fotos e o que mais for de cada um ficam no cadastro de produtos.", "Gerar grade", wxOK | wxICON_INFORMATION, this);
    EndModal(wxID_OK);
}
