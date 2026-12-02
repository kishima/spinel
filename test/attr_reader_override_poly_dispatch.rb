# An attr_reader in a subclass overrides the parent's def on a polymorphic
# receiver too, not only on one whose class is known (attr_override_dispatch).
class Widget
  def value; 0; end
end

class Bar < Widget
  attr_reader :value
  def initialize; @value = 5; end
end

class Plain < Widget
end

class Field < Widget
  def initialize; @v = 7; end
  def value; @v; end
end

# below the reader: still the reader
class SubBar < Bar
end

# a def below the reader wins again
class OverBar < Bar
  def value; 9; end
end

[Bar.new, Plain.new, Field.new, SubBar.new, OverBar.new].each { |w| puts w.value }
