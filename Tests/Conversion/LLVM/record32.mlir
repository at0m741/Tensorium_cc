module attributes {llvm.data_layout = "e-p:32:32-i64:32:64"} {
  tensorium.record_def @Node [i8, !tensorium.ptr<!tensorium.record<@Node>>]
    {alignment = 4 : i64, size = 8 : i64, offsets = array<i64: 0, 4>}
  func.func @next(%p: !tensorium.ptr<!tensorium.record<@Node>>) -> !tensorium.ptr<!tensorium.record<@Node>> {
    %a = tensorium.field_addr %p[1] : <!tensorium.record<@Node>> -> <!tensorium.ptr<!tensorium.record<@Node>>>
    %v = tensorium.load %a : <!tensorium.ptr<!tensorium.record<@Node>>>
    return %v : !tensorium.ptr<!tensorium.record<@Node>>
  }
}
