#pragma once

#include "ClassManifesto.h"
#include "FramePesquisa.h"

// As notas que outros emitiram para a empresa (ver ClassManifesto): busca na Sefaz, manifesta e baixa o XML. Nao e um
// cadastro, porque a pessoa nao inclui nem altera nenhuma: tudo vem da Sefaz.
//
// Usa a FramePesquisa pela procura, pelas paginas e pelas colunas do layout "manifesto", mas fica aberta e nao escolhe um
// registro: os botoes agem em todas as linhas selecionadas, e o Ver detalhes mostra a nota, com o historico.
class FrameManifesto : public FramePesquisa
{
public:
    FrameManifesto(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    bool TemRegistros(void) override { return true; } // e aqui que elas chegam
    wxString ProcurarExcluido(const wxString& texto) override;
    void Escolher(void) override; // Ver detalhes

private:
    std::vector<ClassManifesto::Empresa> empresas;
    wxChoice* m_choEmpresa;
    wxChoice* m_choManifestacao;
    wxCheckBox* m_chkSemXML;
    wxStaticText* m_lblBusca; // a ultima, e quando a Sefaz aceita outra
    wxButton* m_btnManifestar;
    wxButton* m_btnMais;

    const wxString& Empresa(void) const;
    void AplicarFiltros(void);
    void MostrarUltimaBusca(void);
    std::vector<wxString> Escolhidas(void) const; // as chaves. Lanca ERPException se nao houver
    wxString Escolhida(void) const; // a do cursor. Lanca ERPException se nao houver
    ClassSefaz::Executor Esperar(wxWindow* janela);

    void BuscarNaSefaz(void);
    void EscolherManifestacao(void); // o menu com as quatro
    void Manifestar(const wxString& tipo);
    void BaixarXML(void);
    void DarEntrada(void); // abre a Entrada de compra com a nota
    bool BuscarXML(const wxString& nota, const wxString& manifestacao); // para a entrada. Falso se ele nao veio
    void MostrarDanfe(void);
    void MostrarMais(void);
    void SalvarXML(void);
};
