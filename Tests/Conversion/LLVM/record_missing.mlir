module {
  func.func @bad(%p: !tensorium.ptr<!tensorium.record<@Missing>>) {
    %a = tensorium.field_addr %p[0] : <!tensorium.record<@Missing>> -> <i32>
    return
  }
}
