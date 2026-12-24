#ifndef TENSORIUM_LOOP_ATTRS_TD
#define TENSORIUM_LOOP_ATTRS_TD

include "mlir/IR/AttrTypeBase.td"
include "TensoriumDialect.td"

def Tensorium_VectorizeAttr
    : AttrDef<Tensorium_Dialect, "Vectorize"> {

  let mnemonic = "vectorize";

  let summary = "Request loop vectorization with an optional vector width";

  let description = [{
    Requests vectorization of the associated loop.

    When the width is omitted, the vectorization planner
    selects an appropriate width for the target architecture.

    This attribute does not guarantee vectorization legality.
  }];

  let parameters = (ins
    OptionalParameter<"std::optional<int64_t>">:$width
  );

  let assemblyFormat = "(`<` `width` `=` $width^ `>`)?";
  let genVerifyDecl = 1;
}

#endif
