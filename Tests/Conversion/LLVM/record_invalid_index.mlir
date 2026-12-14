module {
  tensorium.record_def @Item [i32] {size = 4 : i64, alignment = 4 : i64, offsets = array<i64: 0>}
  func.func @bad(%p: !tensorium.ptr<!tensorium.record<@Item>>) {
    %a = tensorium.field_addr %p[1] : <!tensorium.record<@Item>> -> <i32>
    return
  }
}
