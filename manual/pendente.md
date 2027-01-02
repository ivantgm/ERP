# O que falta no manual

O manual está pausado desde 26/12/2026. Foi atualizado a pedido em 27/12/2026, em 29/12/2026, em 31/12/2026 e em 02/01/2027, e continua pausado: só mude de novo quando o ivan pedir.
Até lá, cada etapa anota aqui, em poucas linhas, o que mudou para o usuário: a tela, o menu e o que ela faz de novo.

O manual já inclui tudo até 02/01/2027: os cadastros, o estoque, as compras (entrada, conferência e devolução), as notas fiscais (com a nota complementar, a contingência da NF-e e a inutilização), o manifesto do destinatário e o financeiro (com as condições de pagamento).

## Mudanças

- **Operações > Compras > Pedido de compra** (novo, permissão `pedido_compra`): registra o que foi combinado com o fornecedor, com os itens, os valores e impostos previstos, a transportadora, a condição de pagamento e as observações. Não mexe no estoque nem nas contas a pagar.
  - Item: último preço pago e o último deste fornecedor, entrega própria e entregas programadas em partes.
  - Aba Financeiro: parcelas previstas, calculadas pelas entregas e pela condição de pagamento.
  - Botões Duplicar e Anexos (arquivos de até 10 MB). O botão mostra a quantidade, e o mesmo arquivo não entra duas vezes no pedido.
  - Localizar: filtros por situação, fornecedor, produto e período do pedido ou da entrega.
  - Imprimir e E-mail: o pedido em PDF. O e-mail sai pela conta da empresa, e o pedido passa para Enviado.
  - Editar um pedido enviado (permissão `alterar_pedido_enviado`) faz uma revisão, e um aviso fica na tela até ela ser enviada.
  - Botão Mais: Marcar como enviado, Confirmação do fornecedor, Cancelar (o pedido ou alguns itens) e Reabrir (permissão `cancelar_pedido`), e Histórico, com o PDF de cada envio.
  - Aba Envio: revisão, revisão enviada, confirmação, número do pedido no fornecedor e motivo do cancelamento.
  - Botão Gerar entrada: começa a entrada de compra com o que falta chegar. No pedido em digitação, oferece marcar como enviado antes. As colunas Recebido e Falta mostram o saldo de cada item, e Mais > Entradas lista as compras do pedido. Depois de receber uma parte, Cancelar cancela só o que falta.
  - Botão Grade de produtos, em cima dos itens: escolhida a família, uma tabela mostra uma opção nas linhas e outra nas colunas, como cor e tamanho, e cada quantidade vira um item. Mostra também o que já está no pedido: mudar a quantidade muda o item, e apagar tira. Com três opções, a terceira é escolhida em cima. O valor unitário digitado vale para os itens novos. Tab e Shift+Tab andam pelas quantidades, e depois da última o Tab vai para Confirmar.
- **Operações > Compras > Entrada de compra**: coluna Pedido nos itens e botão Pedidos, para dizer de que pedido é cada item. Ao importar a nota, o ERP liga sozinho o pedido que ela cita (xPed). Se ela não cita, e há pedido aberto com os mesmos produtos, a tela de ligação abre com uma proposta.
  - Efetivar mostra quanto cada pedido recebe e quanto ainda falta. Estornar devolve o saldo ao pedido.
  - Efetivar também lista as diferenças entre a nota e o pedido: preço, quantidade a mais, item que não foi pedido e parcela que vence antes. Cadastro de empresas, aba Compras: tolerância de preço, tolerância de quantidade e o que fazer acima delas (só avisar ou exigir permissão). Permissão nova: Aceitar diferença entre a nota e o pedido.
- **Operações > Compras > Entregas pendentes** (novo, permissão `entregas_pendentes`): o que falta chegar dos pedidos, uma linha por entrega, com as atrasadas em vermelho. Filtros por fornecedor, produto, período da entrega e só as atrasadas. Em entrada é o que já está em uma compra ainda não efetivada. Abrir pedido mostra o pedido da linha.
- **Operações > Compras > Devolução de compra**: no item que veio de um pedido, a marca O fornecedor vai repor faz a quantidade voltar a faltar no pedido. Desfazer a devolução tira.
- **Operações > Estoque > Saldo do estoque**: coluna A receber, com o que falta chegar dos pedidos. O produto sem saldo também aparece, se há algo a receber.
- **Pedido de compra, Mais > Adiantamento** (permissão Lançar adiantamento ao fornecedor): cria a conta a pagar do sinal, mostra o que foi pago, usado e está disponível, e cobra do fornecedor o que não vai ser usado. Ao cancelar o pedido, o que está em aberto é excluído, e o que foi pago vira conta a receber.
- **Efetivar a compra**: se o pedido tem adiantamento pago, uma tabela sugere quanto dele vai em cada parcela, e dá para mudar. Em Baixas da conta, essa parte aparece com a forma Adiantamento, e só o estorno da compra desfaz.
- **Fluxo de caixa previsto**: coluna Pedidos de compra, com a opção de não mostrar, e botão Ver pedidos.
- **Cadastro do plano de contas**: uso novo, Adiantamentos a fornecedores. A conta 1.1.05.003 é criada com ele, se o plano ainda tem o grupo Outros créditos.

## Imagens

- As de `produto`, `fornecedor`, `compra`, `compra-item`, `conferencia`, `conferencia-diferencas`, `efetivar-compra`, `devolucao-compra`, `nota-complementar`, `numeros-sem-uso`, `condicao-pagamento`, `gerar-grade`, `movimento-estoque`, `saldo-estoque`, `empresa`, `empresa-cadastro`, `nota`, `nota-item`, `nota-email`, `danfe`, `danfe-nfce`, `usuarios`, `manifesto`, `conta-corrente`, `plano-contas`, `conta-pagar`, `parcelas`, `pagar-contas`, `remanejar`, `extrato`, `conciliacao`, `fluxo-caixa` e `resultado` foram feitas no Linux. As outras são do Windows. Para o lançamento, refaça todas no mesmo sistema.
