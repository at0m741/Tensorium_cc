module {
  func.func @clear(%base: !tensorium.ptr<!tensorium.ptr<f32>>) {
    tensorium.zero_fill %base, 3 : !tensorium.ptr<!tensorium.ptr<f32>>
    return
  }
}
