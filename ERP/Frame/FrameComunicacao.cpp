#include "FrameComunicacao.h"
#include "Grid.h"
#include "Vigencia.h"
#include <wx/filedlg.h>
#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/sstream.h>
#include <wx/xml/xml.h>
#include <map>

static const int MAXIMO = 200; // chamadas na tabela

static wxString NaTela(const wxString& data_hora)
{
    return data_hora.empty() ? data_hora : DataNaTela(data_hora.Left(10).utf8_string()) + " " + data_hora.Mid(11, 8);
}

// Uma tag em cada linha, so para ler: no banco, o texto fica como foi. O que nao for XML aparece inteiro.
static wxString Arrumar(const std::string& texto)
{
    const wxLogNull sem_log;
    wxMemoryInputStream entrada(texto.data(), texto.size());
    wxXmlDocument xml;
    wxString arrumado;
    wxStringOutputStream saida(&arrumado, wxConvUTF8);
    return xml.Load(entrada) && xml.Save(saida, 2) ? arrumado : TextoDoBanco(texto.data(), texto.size());
}

FrameComunicacao::FrameComunicacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& empresa, const wxString& nota)
    : FrameBasico(parent, wxID_ANY, L"Comunicação com a Sefaz", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    database(database)
{
    m_grid = new Grid(this);
    m_grid->SetNomeArquivo("comunicacao_sefaz");
    m_grid->SetMinSize(FromDIP(wxSize(760, 150)));
    m_abas = new wxNotebook(this, wxID_ANY);
    for (int i = 0; i < 2; i++) {
        m_txt[i] = new wxTextCtrl(m_abas, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(760, 260)),
            wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP | wxTE_RICH2);
        m_txt[i]->SetFont(wxFont(wxFontInfo(10).Family(wxFONTFAMILY_TELETYPE)));
        m_abas->AddPage(m_txt[i], i ? "Recebido" : "Enviado");
    }
    wxButton* salvar = new wxButton(this, wxID_ANY, "&Salvar XML...");
    wxButton* fechar = new wxButton(this, wxID_CANCEL, "&Fechar");
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(salvar);
    botoes->AddStretchSpacer();
    botoes->Add(fechar);
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_grid->Janela(), 1, wxEXPAND | wxALL, 8);
    sizer->Add(m_abas, 2, wxEXPAND | wxLEFT | wxRIGHT, 8);
    sizer->Add(botoes, 0, wxEXPAND | wxALL, 8);
    SetSizerAndFit(sizer);
    SetSize(FromDIP(wxSize(980, 660)));
    CentreOnParent();

    static const std::map<wxString, wxString> SERVICOS = { { "NFeStatusServico4", L"Situação da Sefaz" }, { "NFeAutorizacao4", L"Envio da nota" },
        { "NFeConsultaProtocolo4", "Consulta da nota" }, { "NFeRecepcaoEvento4", L"Cancelamento ou correção" },
        { "NFeInutilizacao4", L"Inutilização de números" }, { "NFeDistribuicaoDFe", L"Distribuição de DF-e" } };
    const DataSet dados = database->Execute("SELECT l.id, l.ts_request, l.ts_response, l.servico, l.cstat, l.xmotivo, l.erro, l.id_nota_fiscal, l.url, u.nome "
        "FROM webservice_log l LEFT JOIN usuario u ON u.id = l.u_insert WHERE " +
        (nota.empty() ? "l.id_empresa = " + database->Escapar(empresa) : "l.id_nota_fiscal = " + database->Escapar(nota)) +
        wxString::Format(" ORDER BY l.id DESC LIMIT %d", MAXIMO));
    if (dados.linhas.empty()) {
        throw ERPException(nota.empty() ? L"Esta empresa ainda não se comunicou com a Sefaz." : L"Esta nota ainda não foi enviada à Sefaz.");
    }
    DataSet tabela;
    tabela.colunas = { { "enviado", false, "Enviado" }, { "recebido", false, "Recebido" }, { "servico", false, L"Serviço" },
        { "resposta", false, "Resposta" }, { "nota", true, L"Código da nota" }, { "usuario", false, L"Usuário" }, { "endereco", false, L"Endereço" } };
    for (const std::vector<wxString>& l : dados.linhas) {
        const auto nome = SERVICOS.find(l[3]);
        // A manifestacao e um evento de uma nota que nao e a da empresa.
        const wxString servico = l[3] == "NFeRecepcaoEvento4" && l[7].empty() ? wxString(L"Manifestação do destinatário") : nome != SERVICOS.end() ? nome->second : l[3];
        ids.push_back(l[0]);
        tabela.linhas.push_back({ NaTela(l[1]), l[2].empty() ? wxString("sem resposta") : NaTela(l[2]), servico,
            !l[6].empty() ? l[6] : l[4].empty() ? wxString() : l[4] + " - " + l[5], l[7], l[9], l[8] });
    }
    m_grid->SetDados(tabela);
    if (nota.empty() && dados.linhas.size() == MAXIMO) {
        SetTitle(wxString::Format(L"%s, últimas %d chamadas", GetTitle(), MAXIMO));
    }

    m_grid->Bind(wxEVT_GRID_SELECT_CELL, [this](wxGridEvent& event) {
        event.Skip();
        Mostrar(event.GetRow());
    });
    salvar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        try {
            Salvar();
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    m_grid->Marcar(0);
    Mostrar(0);
    m_abas->SetSelection(xml[1].empty() ? 0 : 1);
    m_grid->SetFocus();
}

void FrameComunicacao::Mostrar(int nova)
{
    if (nova == linha || nova < 0 || nova >= static_cast<int>(ids.size())) {
        return;
    }
    linha = nova;
    wxString avisos[2] = { L"(O que foi enviado não ficou gravado.)", L"(Não houve resposta.)" };
    try {
        const DataSet dados = database->Execute("SELECT HEX(xml_request), HEX(xml_response) FROM webservice_log WHERE id = " + ids[linha]);
        for (int i = 0; i < 2; i++) {
            xml[i] = dados.linhas.empty() ? std::string() : DeHexadecimal(dados.linhas[0][i]);
        }
    }
    catch (const ERPException& e) {
        for (int i = 0; i < 2; i++) {
            xml[i].clear();
            avisos[i] = e.Mensagem();
        }
    }
    for (int i = 0; i < 2; i++) {
        m_txt[i]->ChangeValue(xml[i].empty() ? avisos[i] : Arrumar(xml[i]));
        m_txt[i]->SetInsertionPoint(0);
    }
}

void FrameComunicacao::Salvar(void)
{
    const int qual = m_abas->GetSelection();
    if (xml[qual].empty()) {
        throw ERPException(qual ? L"Esta chamada não teve resposta para salvar." : L"O que foi enviado não ficou gravado.");
    }
    wxFileDialog dialogo(this, "Salvar XML", wxEmptyString, "sefaz-" + ids[linha] + (qual ? "-recebido.xml" : "-enviado.xml"),
        "Arquivo XML (*.xml)|*.xml", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialogo.ShowModal() == wxID_OK) {
        SalvarArquivo(dialogo.GetPath(), xml[qual]);
    }
}
