#include "FrameContingencia.h"
#include "ClassNFCe.h"
#include "ClassRegistro.h"
#include "FrameEspera.h"
#include "Grid.h"
#include "Util.h"
#include <algorithm>

FrameContingencia::FrameContingencia(wxWindow* parent, std::shared_ptr<ClassDatabase> database, bool abrir)
    : FrameBasico(parent, wxID_ANY, L"Notas em contingência", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    database(database)
{
    m_lblAviso = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(880, 300)));
    m_grid->SetNomeArquivo(L"Notas em contingência");
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    m_btnTransmitir = m_grid->AdicionarBotao("&Transmitir todas", wxART_GO_FORWARD, [this] { Transmitir(); }, Grid::Painel::EmCima);
    wxButton* botao = m_grid->AdicionarBotao("&Abrir a nota", wxART_FILE_OPEN, [this] { Abrir(); }, Grid::Painel::EmCima);
    if (abrir) {
        m_grid->Bind(wxEVT_GRID_CELL_LEFT_DCLICK, [this](wxGridEvent&) { Abrir(); });
    }
    else {
        botao->Enable(false);
        botao->SetToolTip(L"Grave ou cancele antes a nota que está na tela.");
    }
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_lblAviso, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizer(principal);
    Procurar();
    Fit();
    CentreOnParent();
    m_grid->SetFocus();
}

void FrameContingencia::Procurar(void)
{
    const wxBusyCursor ampulheta;
    notas = ClassEmissorNFe::EmContingencia(*database);
    DataSet dados;
    dados.colunas = { { "nota", false, "Nota" }, { "cliente", false, "Cliente" }, { "total", true, "Total" }, { "emitida", false, "Emitida em" },
        { "prazo", false, L"Transmitir até" }, { "situacao", false, L"Situação" } };
    for (const ClassEmissorNFe::Contingencia& nota : notas) {
        wxDateTime emitida;
        emitida.ParseISOCombined(nota.emitida.Left(19), ' ');
        dados.linhas.push_back({ nota.nome, nota.cliente, FormatarNumero(nota.total, 2), emitida.Format(L"%d/%m/%Y às %H:%M"), ClassNFCe::PrazoNaTela(nota.prazo),
            wxString(nota.rejeitada ? L"Rejeitada: corrija e emita de novo" : L"Falta transmitir") + (nota.vencida ? L", prazo vencido" : L"") });
    }
    m_grid->SetDados(dados);
    for (int linha = 0; linha < static_cast<int>(notas.size()); linha++) {
        for (int coluna = 0; notas[linha].vencida && coluna < m_grid->GetNumberCols(); coluna++) {
            m_grid->SetCellTextColour(linha, coluna, wxColour(192, 0, 0));
        }
    }
    if (!notas.empty()) {
        m_grid->Marcar(0);
    }
    m_btnTransmitir->Enable(std::any_of(notas.begin(), notas.end(), [](const auto& nota) { return !nota.rejeitada; }));
    m_lblAviso->SetLabelText(notas.empty() ? wxString(L"Nenhuma nota em contingência espera a Sefaz.") :
        wxString(L"Estas notas já estão com os clientes, e a Sefaz ainda não autorizou. Depois do prazo, ela pode recusar ou autorizar com atraso: "
            L"transmita mesmo assim, e avise o contador. Os feriados do estado e da cidade não entram na conta do prazo."));
    m_lblAviso->Wrap(FromDIP(860));
    Layout();
}

void FrameContingencia::Transmitir(void)
{
    const ClassEmissorNFe::Resultado resultado = ClassEmissorNFe(*database, [this](const std::function<void(void)>& tarefa) {
        FrameEspera::Esperar(this, "Transmitindo as notas...", tarefa);
    }).Transmitir();
    Procurar();
    wxMessageBox(resultado.mensagem, "Transmitir", wxOK | (resultado.autorizada ? wxICON_INFORMATION : wxICON_WARNING), this);
}

void FrameContingencia::Abrir(void)
{
    const std::vector<int> linhas = m_grid->LinhasEscolhidas();
    if (linhas.empty()) {
        throw ERPException(L"Escolha uma nota.");
    }
    escolhida = notas[linhas[0]].id;
    EndModal(wxID_OPEN);
}
