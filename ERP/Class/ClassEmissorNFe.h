#pragma once

#include "ClassCadastro.h"
#include "ClassInutilizacao.h"
#include "ClassSefaz.h"
#include <string>

// Emissao da NF-e e da NFC-e: numera, monta, assina, confere com o schema, envia e trata a resposta.
//
// A situacao da nota passa por R ou J (pode ser mudada), E (enviada, sem resposta definitiva) e A (autorizada):
// - tudo ate a assinatura fica em uma transacao: se algo falhar, a nota nao muda e nenhum numero e gasto;
// - o XML assinado e gravado antes do envio, em nota_fiscal_xml. Se a conexao cair, a nota fica em E, e a proxima
//   tentativa consulta a chave antes: a Sefaz pode ter autorizado e so a resposta ter se perdido;
// - rejeitada, volta a poder ser mudada, e usa o mesmo numero na proxima vez.
//
// Sem a Sefaz, a NFC-e sai em contingencia offline: e assinada, impressa e entregue, fica em T, e e transmitida depois, no
// prazo do estado (ver ClassNFCe::Prazo). Se a Sefaz recusar, ela vai para J, e e emitida de novo com o mesmo numero e a mesma data. A
// que ja tinha sido enviada, e ficou em E, continua la, e uma copia dela sai em contingencia (id_substituta). Transmitida a
// copia, o ERP consulta a primeira e, se ela tiver sido autorizada, a cancela.
//
// Com a Sefaz do estado parada, e a SVC ligada por ela (ver ClassSefaz), a NF-e e autorizada na hora pela SVC, e nao fica nada
// para transmitir. A que ficou em E tambem continua la, com uma copia no lugar. So da para saber o que aconteceu com a primeira
// quando a Sefaz do estado volta: ate la, ela fica em PorConferir().
class ClassEmissorNFe
{
public:
    ClassEmissorNFe(ClassDatabase& database, const ClassSefaz::Executor& executor = nullptr) : database(database), executor(executor) {}

    struct Resultado
    {
        bool autorizada = false;
        wxString mensagem; // para mostrar
        bool sem_sefaz = false; // ela nao respondeu, e a nota pode sair em contingencia
        wxString nota;          // so em EmitirNaSVC(): a que saiu
    };
    // Emite um rascunho ou uma rejeitada, e transmite uma em contingencia. Em uma enviada sem resposta, consulta e, se a
    // Sefaz nao tiver, envia de novo. Lanca ERPException se nao der nem para enviar.
    Resultado Emitir(const wxString& nota);

    // Emite uma NFC-e sem a Sefaz. "motivo" vai na nota, com 15 letras ou mais. Devolve a nota que saiu, que e outra se esta
    // ja tinha sido enviada.
    wxString EmitirSemSefaz(const wxString& nota, const wxString& motivo);

    struct SVC
    {
        bool ativa = false;
        wxString nome;  // SVC-AN ou SVC-RS
        wxString texto; // o que ela respondeu
    };
    // Pergunta a SVC do estado da nota se ela esta ligada.
    SVC ConsultarSVC(const wxString& nota);
    // Emite uma NF-e pela SVC. "nota" do resultado e outra se esta ja tinha sido enviada para a Sefaz do estado. Se nada foi
    // processado, tudo fica como estava.
    Resultado EmitirNaSVC(const wxString& nota, const wxString& motivo);

    // As que ficaram sem resposta e tem outra, ja autorizada, no lugar: falta saber se foram autorizadas ou falta cancelar.
    static std::vector<wxString> PorConferir(ClassDatabase& database);
    Resultado Conferir(void); // "autorizada" se nao sobrou nenhuma

    // As NFC-e que ja estao com o cliente, e a Sefaz ainda nao autorizou: falta transmitir ou, se foi rejeitada, corrigir e
    // emitir de novo. A que vence antes vem primeiro.
    struct Contingencia
    {
        wxString id, nome, cliente, total, emitida;
        wxDateTime prazo;
        bool vencida = false, rejeitada = false;
    };
    static std::vector<Contingencia> EmContingencia(ClassDatabase& database);
    struct Alerta
    {
        wxString texto; // vazio se nao houver nenhuma
        bool vencida = false;
    };
    static Alerta Avisar(ClassDatabase& database);

    // As que falta transmitir, das mais antigas para as mais novas, e a transmissao de todas elas.
    static std::vector<wxString> Pendentes(ClassDatabase& database);
    Resultado Transmitir(void);

    struct Arquivo
    {
        wxString nome; // sugerido, com a chave
        std::string xml;
    };
    // O XML da nota: o que vai para o cliente, com o protocolo, ou o assinado, se ainda nao foi autorizada. Lanca
    // ERPException se nao houver.
    static Arquivo LerXML(ClassDatabase& database, const wxString& nota);

    // ---- Tambem para os eventos (ver ClassEventoNFe)

    // Poe a assinatura: "info", o infNFe ou o infEvento, e ela ficam dentro de um elemento com este nome.
    // "suplemento" fica entre os dois, sem ser assinado.
    static std::string Assinar(const std::string& nome, const std::string& atributos, const std::string& info, const ClassCertificado& certificado,
        const std::string& suplemento = std::string());
    // Uma linha para a nota ("evento" vazio) e uma para cada evento: o que tem o protocolo toma o lugar do que foi enviado.
    static void GravarXML(ClassDatabase& database, const wxString& nota, const wxString& evento, const std::string& xml);
    static wxString Edicao(const ClassDatabase& database); // u_edit e ts_edit, para um update

private:
    ClassDatabase& database;
    ClassSefaz::Executor executor;

    struct Dados // da nota, no banco
    {
        wxString id, situacao, empresa, modelo, chave, serie, numero, ambiente, forma, contingencia, motivo, substituta, devolucao;
        bool EhNFCe(void) const { return modelo == "65"; }
        bool SemSefaz(void) const { return forma == "9"; }
        bool NaSVC(void) const { return forma == "6" || forma == "7"; }
        wxString Nome(void) const { return (EhNFCe() ? "NFC-e " : "NF-e ") + numero; }
        wxString Operacao(void) const { return devolucao.empty() ? L"venda" : L"devolução"; } // para as mensagens
        wxString Volta(void) const { return SemSefaz() ? "T" : situacao == "J" ? "J" : "R"; } // a situacao, se nada foi processado
    };
    Dados Ler(const wxString& nota) const;
    void ConferirEmpresa(const Dados& dados) const;
    ClassInutilizacao::Numeracao DonaDoNumero(const Dados& dados) const; // sem a empresa, se ela mudou de CNPJ
    void Numerar(Dados& dados, const ClassSefaz& sefaz);
    std::string Preparar(Dados& dados, const ClassSefaz& sefaz); // devolve a NFe
    Resultado Enviar(const Dados& dados, ClassSefaz& sefaz, const std::string& nfe);
    wxString Motivo(const wxString& digitado) const; // o da contingencia. Lanca ERPException se for curto ou longo
    wxString Copiar(const Dados& dados); // devolve a nova, que fica no lugar desta
    void DesfazerCopia(const wxString& anterior, const wxString& copia);
    // A que ficou sem resposta, com a nova ja autorizada. "autorizada" se nao falta mais nada nela.
    Resultado Resolver(const Dados& anterior, const Dados& nova);
    // Antes de emitir, pelo estado, a que esta no lugar de outra. Devolve false, com o motivo, se e melhor nao emitir.
    bool ConferirAnterior(const Dados& nova, ClassSefaz& sefaz, Resultado& resultado);
    void NaoChegou(const Dados& dados, ClassSefaz::Resposta resposta, const Dados& nova); // e o numero dela fica sem uso
    Resultado Consultar(Dados dados, ClassSefaz& sefaz, const std::string& nfe, bool reenviar);
    Resultado Autorizada(const Dados& dados, const std::string& nfe, const std::string& protocolo);
    // "sem_numero": o numero ja e de outra nota na Sefaz, e a proxima tentativa pega outro.
    Resultado Rejeitada(const Dados& dados, const ClassSefaz::Resposta& resposta, bool sem_numero);
    wxString Cancelada(const Dados& dados, const ClassSefaz::Resposta& resposta); // na Sefaz. Devolve o que mudou alem da nota
    void Mudar(const Dados& dados, const wxString& situacao, const ClassSefaz::Resposta& resposta, const wxString& mais = wxString());
};
