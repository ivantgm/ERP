#include "FrameOrdenacao.h"
#include <algorithm>

FrameOrdenacao::FrameOrdenacao(wxWindow* parent, const std::vector<Campo>& campos, const std::vector<OrdemCampo>& ordem)
    : FrameBasico(parent, wxID_ANY, L"Ordenação da pesquisa", wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER)
{
    for (size_t i = 0; i < campos.size(); i++) {
        itens.push_back({ campos[i], i, false, false });
    }
    size_t usados = 0;
    for (const OrdemCampo& campo : ordem) {
        const auto item = std::find_if(itens.begin() + usados, itens.end(),
            [&](const Item& outro) { return outro.campo.coluna == campo.coluna; });
        if (item != itens.end()) {
            item->usado = true;
            item->decrescente = campo.decrescente;
            std::rotate(itens.begin() + usados, item, item + 1);
            usados++;
        }
    }

    wxArrayString linhas; // os textos entram depois; o wxWidgets 3.2 nao aceita um vector aqui
    linhas.Add(wxEmptyString, itens.size());
    m_lista = new wxCheckListBox(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(300, 200)), linhas);
    m_btnSubir = new wxButton(this, wxID_ANY, "&Subir");
    m_btnDescer = new wxButton(this, wxID_ANY, "&Descer");
    wxButton* restaurar = new wxButton(this, wxID_ANY, L"&Restaurar padrão");
    m_choSentido = new wxChoice(this, wxID_ANY);
    m_choSentido->Append("Crescente");
    m_choSentido->Append("Decrescente");

    wxBoxSizer* lateral = new wxBoxSizer(wxVERTICAL);
    lateral->Add(m_btnSubir, 0, wxEXPAND);
    lateral->Add(m_btnDescer, 0, wxEXPAND | wxTOP, 6);
    lateral->Add(restaurar, 0, wxEXPAND | wxTOP, 18);
    wxBoxSizer* meio = new wxBoxSizer(wxHORIZONTAL);
    meio->Add(m_lista, 1, wxEXPAND | wxRIGHT, 8);
    meio->Add(lateral);
    wxBoxSizer* sentido = new wxBoxSizer(wxHORIZONTAL);
    sentido->Add(new wxStaticText(this, wxID_ANY, "Sentido do campo:"), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    sentido->Add(m_choSentido, 1);
    wxButton* ok = new wxButton(this, wxID_OK, "&OK");
    ok->SetDefault();
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(ok);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(new wxStaticText(this, wxID_ANY, L"Marque os campos da ordenação. O primeiro vale mais:"), 0, wxALL, 10);
    principal->Add(meio, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(sentido, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(new wxStaticText(this, wxID_ANY, L"A nova ordenação só vale na próxima pesquisa.\n\n"
        L"Sem nenhum marcado, vem primeiro o que mais se parece com o texto procurado.\n"
        L"A escolha fica salva para o seu usuário, neste computador."), 0, wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);

    m_lista->Bind(wxEVT_LISTBOX, [this](wxCommandEvent& event) { Escolher(event.GetSelection()); });
    m_lista->Bind(wxEVT_CHECKLISTBOX, [this](wxCommandEvent& event) {
        const int item = event.GetInt();
        const bool usado = m_lista->IsChecked(item);
        CallAfter([this, item, usado] { Usar(item, usado); }); // muda a lista, e o clique ainda esta nela
    });
    m_choSentido->Bind(wxEVT_CHOICE, [this](wxCommandEvent& event) {
        const size_t item = m_lista->GetSelection();
        itens[item].decrescente = event.GetSelection() == 1;
        Mostrar(item);
    });
    m_btnSubir->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Mover(-1); });
    m_btnDescer->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Mover(1); });
    restaurar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        for (Item& item : itens) {
            item.usado = item.decrescente = false;
        }
        std::sort(itens.begin(), itens.end(), [](const Item& a, const Item& b) { return a.posicao < b.posicao; });
        Mostrar(0);
    });

    Mostrar(0);
    m_lista->SetFocus();
    CentreOnParent();
}

std::vector<OrdemCampo> FrameOrdenacao::Ordem(void) const
{
    std::vector<OrdemCampo> ordem;
    for (const Item& item : itens) {
        if (item.usado) {
            ordem.push_back({ item.campo.coluna, item.decrescente });
        }
    }
    return ordem;
}

void FrameOrdenacao::Mostrar(size_t escolhido)
{
    for (size_t i = 0; i < itens.size(); i++) {
        const Item& item = itens[i];
        const wxString texto = item.usado
            ? wxString::Format(L"%dº  %s, %s", static_cast<int>(i) + 1, item.campo.titulo,
                item.decrescente ? "decrescente" : "crescente")
            : item.campo.titulo;
        if (m_lista->GetString(i) != texto) {
            m_lista->SetString(i, texto);
        }
        m_lista->Check(i, item.usado);
    }
    Escolher(escolhido);
}

void FrameOrdenacao::Escolher(size_t item)
{
    m_lista->SetSelection(static_cast<int>(item));
    m_choSentido->SetSelection(itens[item].decrescente ? 1 : 0);
    m_choSentido->Enable(itens[item].usado);
    m_btnSubir->Enable(itens[item].usado && item > 0);
    m_btnDescer->Enable(itens[item].usado && item + 1 < itens.size() && itens[item + 1].usado);
}

// O marcado vira o ultimo da ordenacao, e o desmarcado volta ao lugar dele.
void FrameOrdenacao::Usar(size_t item, bool usado)
{
    if (itens[item].usado == usado) {
        return;
    }
    Item mudado = itens[item];
    mudado.usado = usado;
    mudado.decrescente = false;
    itens.erase(itens.begin() + item);
    const auto lugar = std::find_if(itens.begin(), itens.end(), [&](const Item& outro) {
        return !outro.usado && (usado || outro.posicao > mudado.posicao);
    });
    Mostrar(itens.insert(lugar, mudado) - itens.begin());
}

void FrameOrdenacao::Mover(int passo)
{
    const int item = m_lista->GetSelection();
    std::swap(itens[item], itens[item + passo]);
    Mostrar(item + passo);
    if (!(passo < 0 ? m_btnSubir : m_btnDescer)->IsEnabled()) {
        m_lista->SetFocus(); // chegou na ponta: senao o foco iria para o Restaurar
    }
}
