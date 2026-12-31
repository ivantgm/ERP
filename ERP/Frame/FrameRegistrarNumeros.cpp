#include "FrameRegistrarNumeros.h"
#include "FrameEspera.h"
#include <wx/valtext.h>

FrameRegistrarNumeros::FrameRegistrarNumeros(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& empresa,
    const std::vector<ClassInutilizacao::Faixa>& faixas, bool dispensa)
    : FrameBasico(parent, wxID_ANY, L"Números sem uso", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    database(database), empresa(empresa), faixas(faixas), dispensa(dispensa)
{
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    if (faixas.size() > 1) {
        long quantos = 0;
        for (const ClassInutilizacao::Faixa& faixa : faixas) {
            quantos += faixa.ultimo - faixa.primeiro + 1;
        }
        principal->Add(new wxStaticText(this, wxID_ANY, wxString::Format(L"As %zu faixas selecionadas, com %ld números, vão ficar com o mesmo motivo.",
            faixas.size(), quantos)), 0, wxLEFT | wxRIGHT | wxTOP, 12);
    }
    else {
        const ClassInutilizacao::Faixa faixa = faixas.empty() ? ClassInutilizacao::Faixa() : faixas[0];
        const auto numero = [this](const wxString& valor, int largura, int letras) {
            wxTextCtrl* campo = new wxTextCtrl(this, wxID_ANY, valor, wxDefaultPosition, FromDIP(wxSize(largura, -1)), wxTE_RIGHT, wxTextValidator(wxFILTER_DIGITS));
            campo->SetMaxLength(letras);
            return campo;
        };
        const auto texto = [](long valor) { return valor ? wxString::Format("%ld", valor) : wxString(); };
        m_choModelo = new wxChoice(this, wxID_ANY);
        m_choModelo->Append("NF-e");
        m_choModelo->Append("NFC-e");
        m_choModelo->SetSelection(faixa.modelo == "65" ? 1 : 0);
        m_txtSerie = numero(faixa.serie, 50, 3);
        m_txtPrimeiro = numero(texto(faixa.primeiro), 90, 9);
        m_txtUltimo = numero(texto(faixa.ultimo), 90, 9);
        wxBoxSizer* linha = new wxBoxSizer(wxHORIZONTAL);
        const auto campo = [&](const wxString& rotulo, wxWindow* controle) {
            linha->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
            linha->Add(controle, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 14);
        };
        campo("Modelo:", m_choModelo);
        campo(L"Série:", m_txtSerie);
        campo(L"Do número:", m_txtPrimeiro);
        campo(L"Até o número:", m_txtUltimo);
        principal->Add(linha, 0, wxLEFT | wxRIGHT | wxTOP, 12);
    }

    m_optSemUso = new wxRadioButton(this, wxID_ANY, dispensa ? L"Ficaram &sem uso, e basta guardar aqui o motivo" :
        L"Ficaram &sem uso, e a inutilização vai ser pedida à Sefaz", wxDefaultPosition, wxDefaultSize, wxRB_GROUP);
    m_optUsado = new wxRadioButton(this, wxID_ANY, L"Já foram &usados ou inutilizados em outro programa");
    m_optSemUso->SetValue(true);
    principal->Add(m_optSemUso, 0, wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_optUsado, 0, wxLEFT | wxRIGHT | wxTOP, 12);

    m_txtMotivo = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(520, 80)), wxTE_MULTILINE);
    m_lblTamanho = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_btnRegistrar = new wxButton(this, wxID_OK, "&Registrar");
    principal->Add(new wxStaticText(this, wxID_ANY, "Motivo:"), 0, wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_txtMotivo, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(m_lblTamanho, 1, wxALIGN_CENTER_VERTICAL);
    botoes->Add(m_btnRegistrar);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 12);
    MostrarTamanho();
    MudarBotao();
    SetSizerAndFit(principal);
    CentreOnParent();
    if (faixas.empty()) {
        m_txtSerie->SetFocus();
    }
    else {
        m_txtMotivo->SetFocus();
    }

    m_txtMotivo->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { MostrarTamanho(); });
    for (wxRadioButton* opcao : { m_optSemUso, m_optUsado }) {
        opcao->Bind(wxEVT_RADIOBUTTON, [this](wxCommandEvent&) { MudarBotao(); });
    }
    m_btnRegistrar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        try {
            if (Registrar()) {
                EndModal(wxID_OK);
            }
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
}

void FrameRegistrarNumeros::MudarBotao(void)
{
    m_btnRegistrar->SetLabel(Pede() ? "&Inutilizar" : "&Registrar");
    Layout();
}

void FrameRegistrarNumeros::MostrarTamanho(void)
{
    m_lblTamanho->SetLabel(wxString::Format("%zu letras, de %zu a %zu", m_txtMotivo->GetValue().Strip(wxString::both).length(), ClassInutilizacao::MINIMO,
        ClassInutilizacao::MAXIMO));
}

ClassInutilizacao::Faixa FrameRegistrarNumeros::Digitada(void) const
{
    ClassInutilizacao::Faixa faixa;
    faixa.modelo = m_choModelo->GetSelection() == 1 ? "65" : "55";
    long serie = 0;
    if (!m_txtSerie->GetValue().ToLong(&serie)) {
        throw ERPException(L"Informe a série.");
    }
    faixa.serie = wxString::Format("%ld", serie); // sem os zeros da frente
    if (!m_txtPrimeiro->GetValue().ToLong(&faixa.primeiro)) {
        throw ERPException(L"Informe o primeiro número.");
    }
    if (m_txtUltimo->IsEmpty()) { // e um so
        faixa.ultimo = faixa.primeiro;
    }
    else if (!m_txtUltimo->GetValue().ToLong(&faixa.ultimo)) {
        throw ERPException(L"O último número não é válido.");
    }
    return faixa;
}

bool FrameRegistrarNumeros::Registrar(void)
{
    const std::vector<ClassInutilizacao::Faixa> quais = m_choModelo ? std::vector<ClassInutilizacao::Faixa>{ Digitada() } : faixas;
    if (!Pede()) {
        const wxBusyCursor ampulheta;
        ClassInutilizacao(*database).Registrar(empresa, quais, m_optUsado->GetValue() ? ClassInutilizacao::USADO_FORA : ClassInutilizacao::CONTROLE_INTERNO,
            m_txtMotivo->GetValue());
        return true;
    }
    wxString texto;
    const size_t MOSTRAR = 10; // o resto nao cabe na mensagem
    for (size_t i = 0; i < std::min(quais.size(), MOSTRAR); i++) {
        texto += "\n" + (quais[i].primeiro == quais[i].ultimo ? wxString("- ") : wxString::Format("- %ld ", quais[i].ultimo - quais[i].primeiro + 1)) + quais[i].Texto();
    }
    if (quais.size() > MOSTRAR) {
        texto += wxString::Format(L"\n- e mais %zu faixas", quais.size() - MOSTRAR);
    }
    if (wxMessageBox(L"Pedir à Sefaz a inutilização?\n" + texto + L"\n\nIsso não tem volta: esses números nunca mais poderão ser usados em uma nota.",
            "Inutilizar", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
        return false;
    }
    const ClassInutilizacao::Resultado resultado = ClassInutilizacao(*database).Inutilizar(empresa, quais, m_txtMotivo->GetValue(),
        [this](const std::function<void(void)>& tarefa) { FrameEspera::Esperar(this, "Esperando a resposta da Sefaz...", tarefa); });
    wxMessageBox(resultado.mensagem, "Inutilizar", wxOK | (resultado.certo ? wxICON_INFORMATION : wxICON_WARNING), this);
    return resultado.enviou; // senao, o motivo digitado fica para tentar de novo
}
